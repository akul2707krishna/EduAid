/*
 * EduAid demo backend - small cross-platform HTTP server in C.
 * Build on Windows (MinGW): gcc main.c -o eduaid.exe -lws2_32
 * Build on Linux/macOS: gcc main.c -o eduaid
 * Run from the EduAid project root: ./backend/eduaid (or backend\\eduaid.exe)
 *
 * Prototype only: no authentication, HTTPS, database engine, or production hardening.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  typedef SOCKET socket_t;
  #define CLOSESOCK closesocket
  #define SOCK_ERR INVALID_SOCKET
#else
  #include <unistd.h>
  #include <sys/types.h>
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <arpa/inet.h>
  typedef int socket_t;
  #define CLOSESOCK close
  #define SOCK_ERR (-1)
#endif

#define PORT 8080
#define BUFFER_SIZE 16384

static void send_all(socket_t client, const char *data) {
    size_t left = strlen(data);
    while (left > 0) {
        int sent = send(client, data, (int)left, 0);
        if (sent <= 0) return;
        data += sent;
        left -= (size_t)sent;
    }
}
static void respond(socket_t c, const char *status, const char *type, const char *body) {
    char header[512];
    snprintf(header, sizeof(header),
        "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
        "Connection: close\r\nX-Content-Type-Options: nosniff\r\n\r\n",
        status, type, strlen(body));
    send_all(c, header);
    send_all(c, body);
}
static void json_message(socket_t c, const char *status, int success, const char *message) {
    char body[512];
    snprintf(body, sizeof(body), "{\"success\":%s,\"message\":\"%s\"}",
             success ? "true" : "false", message);
    respond(c, status, "application/json; charset=utf-8", body);
}
/* Extract a simple JSON string value. Handles common escaped quote/backslash cases. */
static int json_value(const char *json, const char *key, char *out, size_t cap) {
    char needle[100];
    snprintf(needle, sizeof(needle), "\"%s\"", key);
    const char *p = strstr(json, needle);
    if (!p) return 0;
    p = strchr(p + strlen(needle), ':');
    if (!p) return 0;
    p++;
    while (*p && isspace((unsigned char)*p)) p++;
    if (*p++ != '"') return 0;
    size_t n = 0;
    while (*p && *p != '"' && n + 1 < cap) {
        if (*p == '\\' && p[1]) p++;
        out[n++] = *p++;
    }
    out[n] = '\0';
    return *p == '"';
}
static int valid_text(const char *s, size_t max) {
    size_t n = strlen(s);
    if (n == 0 || n > max) return 0;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)s[i] < 32) return 0;
    return 1;
}
static void csv_field(FILE *f, const char *s) {
    /* Replace commas/newlines so a submitted value cannot create extra CSV columns/rows. */
    for (; *s; s++) {
        if (*s == ',' || *s == '\n' || *s == '\r') fputc(' ', f);
        else fputc(*s, f);
    }
}
static int append_record(const char *path, const char *header,
                         const char **fields, int count) {
    FILE *f = fopen(path, "a+");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    if (ftell(f) == 0) fprintf(f, "%s\n", header);
    for (int i = 0; i < count; i++) {
        if (i) fputc(',', f);
        csv_field(f, fields[i]);
    }
    fputc('\n', f);
    fclose(f);
    return 1;
}
static void serve_file(socket_t c, const char *path) {
    const char *file = NULL, *type = "text/plain; charset=utf-8";
    if (strcmp(path, "/") == 0 || strcmp(path, "/index.html") == 0) {
        file = "frontend/index.html"; type = "text/html; charset=utf-8";
    } else if (strcmp(path, "/style.css") == 0) {
        file = "frontend/style.css"; type = "text/css; charset=utf-8";
    } else if (strcmp(path, "/script.js") == 0) {
        file = "frontend/script.js"; type = "application/javascript; charset=utf-8";
    } else {
        json_message(c, "404 Not Found", 0, "Page not found."); return;
    }
    FILE *f = fopen(file, "rb");
    if (!f) { json_message(c, "404 Not Found", 0, "Frontend file not found. Run the server from the EduAid root folder."); return; }
    fseek(f, 0, SEEK_END); long size = ftell(f); rewind(f);
    char *body = (char *)malloc((size_t)size + 1);
    if (!body) { fclose(f); json_message(c, "500 Internal Server Error", 0, "Out of memory."); return; }
    size_t got = fread(body, 1, (size_t)size, f); fclose(f); body[got] = '\0';
    char header[512];
    snprintf(header, sizeof(header),
        "HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n",
        type, got);
    send_all(c, header);
    /* send_all uses strlen, which is fine for these text assets. */
    send_all(c, body);
    free(body);
}
static void handle_client(socket_t client) {
    char request[BUFFER_SIZE + 1];
    int total = 0, n;
    int header_end = -1, expected_total = -1;
    while (total < BUFFER_SIZE) {
        n = recv(client, request + total, BUFFER_SIZE - total, 0);
        if (n <= 0) break;
        total += n;
        request[total] = '\0';
        if (header_end < 0) {
            char *marker = strstr(request, "\r\n\r\n");
            if (marker) {
                header_end = (int)(marker - request) + 4;
                int content_length = 0;
                char *cl = strstr(request, "Content-Length:");
                if (!cl) cl = strstr(request, "content-length:");
                if (cl) content_length = atoi(strchr(cl, ':') + 1);
                if (content_length < 0 || content_length > BUFFER_SIZE - header_end)
                    content_length = 0;
                expected_total = header_end + content_length;
            }
        }
        if (header_end >= 0 && total >= expected_total) break;
    }
    if (total <= 0) return;
    request[total] = '\0';

    char method[8] = {0}, path[256] = {0};
    sscanf(request, "%7s %255s", method, path);
    char *body = header_end >= 0 ? request + header_end : request + total;

    if (strcmp(method, "GET") == 0) {
        if (strncmp(path, "/api/health", 11) == 0) {
            json_message(client, "200 OK", 1, "EduAid C backend is running.");
        } else serve_file(client, path);
        return;
    }
    if (strcmp(method, "POST") != 0) {
        json_message(client, "405 Method Not Allowed", 0, "Method not allowed."); return;
    }

    if (strcmp(path, "/api/register") == 0) {
        char name[100], email[140], course[120];
        if (!json_value(body, "name", name, sizeof(name)) ||
            !json_value(body, "email", email, sizeof(email)) ||
            !json_value(body, "course", course, sizeof(course)) ||
            !valid_text(name, 80) || !valid_text(email, 120) || !valid_text(course, 100) ||
            !strchr(email, '@')) {
            json_message(client, "400 Bad Request", 0, "Please enter a valid name, email and course."); return;
        }
        const char *fields[] = {name, email, course};
        if (!append_record("data/students.csv", "name,email,course", fields, 3)) {
            json_message(client, "500 Internal Server Error", 0, "Could not save student record. Check the data folder."); return;
        }
        json_message(client, "201 Created", 1, "Student profile saved successfully. Welcome to EduAid!");
        return;
    }
    if (strcmp(path, "/api/request") == 0) {
        char name[100], category[100], message[520];
        if (!json_value(body, "name", name, sizeof(name)) ||
            !json_value(body, "category", category, sizeof(category)) ||
            !json_value(body, "message", message, sizeof(message)) ||
            !valid_text(name, 80) || !valid_text(category, 80) || !valid_text(message, 500)) {
            json_message(client, "400 Bad Request", 0, "Please complete all support request fields."); return;
        }
        const char *fields[] = {name, category, message};
        if (!append_record("data/requests.csv", "name,category,message", fields, 3)) {
            json_message(client, "500 Internal Server Error", 0, "Could not save request. Check the data folder."); return;
        }
        json_message(client, "201 Created", 1, "Your support request has been recorded. Thank you!");
        return;
    }
    json_message(client, "404 Not Found", 0, "API endpoint not found.");
}

int main(void) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        puts("Could not start Winsock."); return 1;
    }
#endif
    socket_t server = socket(AF_INET, SOCK_STREAM, 0);
    if (server == SOCK_ERR) { puts("Could not create server socket."); return 1; }
    int opt = 1;
#ifdef _WIN32
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));
#else
    setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif
    struct sockaddr_in address;
    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(PORT);
    if (bind(server, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        listen(server, 10) < 0) {
        puts("Could not bind to port 8080. Is another app using it?");
        CLOSESOCK(server);
#ifdef _WIN32
        WSACleanup();
#endif
        return 1;
    }
    printf("EduAid C backend is running at http://localhost:%d\n", PORT);
    puts("Keep this terminal open. Press Ctrl+C to stop.");
    for (;;) {
        socket_t client = accept(server, NULL, NULL);
        if (client == SOCK_ERR) continue;
        handle_client(client);
        CLOSESOCK(client);
    }
    CLOSESOCK(server);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
