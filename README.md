# EduAid — Student Support Platform

**EduAid** is a student-built social-impact prototype designed to make educational support easier to discover. It provides a responsive landing page, curated learning links, a student registration form, and a support-request form.

## Features

- Responsive frontend built with HTML, CSS and JavaScript.
- Backend written in C using a small cross-platform HTTP server.
- Student registration saved to `data/students.csv`.
- Support requests saved to `data/requests.csv`.
- Curated links to DIKSHA, SWAYAM, NPTEL and the National Scholarship Portal.
- Simple health endpoint at `/api/health`.

## Project structure

```text
EduAid/
├── frontend/
│   ├── index.html
│   ├── style.css
│   └── script.js
├── backend/
│   └── main.c
├── data/
│   └── .gitkeep
├── .gitignore
└── README.md
```

## Requirements

- GCC compiler (MinGW-w64 on Windows, GCC/Clang on Linux or macOS).
- A modern web browser.
- Git is optional if you upload using the GitHub website.

## Run on Windows (VS Code terminal)

1. Install a GCC toolchain such as MinGW-w64 and make sure `gcc` is on PATH.
2. Open the **EduAid project root** in VS Code.
3. Open Terminal → New Terminal.
4. Compile:

   ```bash
   gcc backend/main.c -o backend/eduaid.exe -lws2_32
   ```

5. Run from the project root:

   ```powershell
   .\backend\eduaid.exe
   ```

6. Open `http://localhost:8080` in your browser.

## Run on Linux / macOS

From the project root:

```bash
gcc backend/main.c -o backend/eduaid
./backend/eduaid
```

Then visit `http://localhost:8080`.

## Test the backend

Open this URL while the server is running:

`http://localhost:8080/api/health`

It should return a success message. Then submit the student and support forms from the website. The server creates these files when the first record is submitted:

- `data/students.csv`
- `data/requests.csv`

Keep the terminal running while using the website. Stop the server with `Ctrl+C`.

## Upload to GitHub using the website

1. Go to https://github.com/new and create a repository named `EduAid`.
2. Choose Public if your event permits public repositories. Do not add a second README if you already have this one locally.
3. Open the new empty repository and choose **Add file → Upload files**.
4. Upload the project files and folders. If GitHub's web uploader does not preserve folders from your selection, create each folder in GitHub and upload its files, or upload a ZIP only as an extra archive (not as the only source).
5. Add a commit message such as `Add EduAid full-stack prototype`.
6. Select **Commit changes**.

## Important limitations

This is a hackathon/demo prototype, not a production service. It does not include user authentication, password storage, HTTPS, rate limiting, database transactions, or production security hardening. Do not enter real personal or sensitive information. The CSV files are local to the computer running the C server. GitHub Pages can host only the static frontend; it cannot run this C backend. For an online full-stack deployment, host the compiled C server on a separate server and configure the frontend API URL accordingly.

## Social impact

EduAid aims to reduce the first-step barrier for students by bringing learning links and a simple support-request channel together in one accessible interface.
