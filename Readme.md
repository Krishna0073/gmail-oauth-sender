# Gmail OAuth Sender (C++)

A small Windows console program that sends an email through your Gmail
account using Google Sign-In (OAuth 2.0) — no app password or plaintext
password is ever typed into the program.

## How it works
1. Opens your browser to Google's real sign-in page.
2. After you approve access, Google redirects to a local page the program
   is listening for, handing back a one-time code.
3. The program exchanges that code for an access token.
4. It sends your message through the Gmail API using that token.

## Requirements
- Windows
- MinGW-w64 (e.g. via [MSYS2](https://www.msys2.org), UCRT64 environment)
- A Google Cloud project with the Gmail API enabled and an OAuth
  **Desktop app** client (Client ID + Client Secret)

## Setup
1. In `gmail_oauth_send.cpp`, replace the placeholders near the top with
   your own OAuth Client ID and Client Secret:
   ```cpp
   static const std::wstring CLIENT_ID = L"YOUR_CLIENT_ID.apps.googleusercontent.com";
   static const std::wstring CLIENT_SECRET = L"YOUR_CLIENT_SECRET";
   ```
   **Never commit real values here** — keep them out of version control.

2. Build:
   ```powershell
   g++ -std=c++17 gmail_oauth_send.cpp -o gmail_oauth_send.exe -lwinhttp -lws2_32
   ```

3. Run:
   ```powershell
   .\gmail_oauth_send.exe
   ```
   Sign in with your Google account when the browser opens, then enter
   the recipient, subject, and message. Finish the message with a single
   `.` on its own line.

## Notes
- Only the `gmail.send` scope is requested — this program can send mail
  on your behalf but cannot read your inbox.
- While the Google Cloud project is in "Testing" mode, only accounts
  listed as test users can sign in.