// Windows only. Signs in with your real Google account (no password typed
// here, no App Password) and sends one email via the Gmail API.
// Build: g++ -std=c++17 gmail_oauth_send.cpp -o gmail_oauth_send.exe -lwinhttp -lws2_32

#include <winsock2.h>
#include <windows.h>
#include <winhttp.h>

#include <cstring>
#include <iostream>
#include <sstream>
#include <string>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "ws2_32.lib")

static const std::wstring CLIENT_ID = L"YOUR_CLIENT_ID.apps.googleusercontent.com";
static const std::wstring CLIENT_SECRET = L"YOUR_CLIENT_SECRET";

static const int LOCAL_PORT = 8080;

static std::wstring toWide(const std::string &s)
{
    return std::wstring(s.begin(), s.end());
}

// Minimal base64, with URL-safe variant for the email body
static std::string base64(const std::string &in, bool urlSafe)
{
    static const char *tbl =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    int val = 0, bits = -6;
    for (unsigned char c : in)
    {
        val = (val << 8) + c;
        bits += 8;
        while (bits >= 0)
        {
            out.push_back(tbl[(val >> bits) & 0x3F]);
            bits -= 6;
        }
    }
    if (bits > -6)
        out.push_back(tbl[((val << 8) >> (bits + 8)) & 0x3F]);
    while (out.size() % 4)
        out.push_back('=');
    if (urlSafe)
    {
        for (char &c : out)
        {
            if (c == '+')
                c = '-';
            if (c == '/')
                c = '_';
        }
        while (!out.empty() && out.back() == '=')
            out.pop_back();
    }
    return out;
}

// POST to an HTTPS host and return the response body
static std::string httpsPost(const std::wstring &host, const std::wstring &path,
                             const std::wstring &extraHeaders,
                             const std::string &body)
{
    std::string result;
    HINTERNET hSession = WinHttpOpen(L"GmailOAuthSend/1.0",
                                     WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession)
        return result;
    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect)
    {
        WinHttpCloseHandle(hSession);
        return result;
    }
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", path.c_str(), NULL,
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                            WINHTTP_FLAG_SECURE);
    if (hRequest)
    {
        BOOL ok = WinHttpSendRequest(hRequest, extraHeaders.c_str(), (DWORD)-1,
                                     (LPVOID)body.data(), (DWORD)body.size(),
                                     (DWORD)body.size(), 0);
        if (ok && WinHttpReceiveResponse(hRequest, NULL))
        {
            DWORD avail = 0;
            while (WinHttpQueryDataAvailable(hRequest, &avail) && avail > 0)
            {
                std::string chunk(avail, 0);
                DWORD read = 0;
                WinHttpReadData(hRequest, chunk.data(), avail, &read);
                chunk.resize(read);
                result += chunk;
            }
        }
        WinHttpCloseHandle(hRequest);
    }
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return result;
}

static std::string jsonField(const std::string &json, const std::string &key)
{
    for (const std::string &pat : {"\"" + key + "\":\"", "\"" + key + "\": \""})
    {
        size_t p = json.find(pat);
        if (p != std::string::npos)
        {
            p += pat.size();
            size_t end = json.find('"', p);
            return json.substr(p, end - p);
        }
    }
    return "";
}
// Wait once for Google's browser redirect to http://localhost:PORT/?code=...
static std::string waitForAuthCode()
{
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(LOCAL_PORT);
    bind(listener, (sockaddr *)&addr, sizeof(addr));
    listen(listener, 1);

    SOCKET client = accept(listener, NULL, NULL);
    char buf[4096] = {0};
    recv(client, buf, sizeof(buf) - 1, 0);
    std::string request(buf);

    const char *reply =
        "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n"
        "<html><body>Signed in. You can close this tab and return to the program.</body></html>";
    send(client, reply, (int)strlen(reply), 0);
    closesocket(client);
    closesocket(listener);
    WSACleanup();

    size_t p = request.find("code=");
    if (p == std::string::npos)
        return "";
    p += 5;
    size_t end = request.find_first_of(" &", p);
    std::string code = request.substr(p, end - p);

    // URL-decode %XX sequences (the code often contains '/' as %2F)
    std::string decoded;
    for (size_t i = 0; i < code.size(); ++i)
    {
        if (code[i] == '%' && i + 2 < code.size())
        {
            decoded += (char)std::stoi(code.substr(i + 1, 2), nullptr, 16);
            i += 2;
        }
        else
        {
            decoded += code[i];
        }
    }
    return decoded;
}

int main()
{
    std::wstring redirect = L"http://localhost:" + std::to_wstring(LOCAL_PORT) + L"/";
    std::wstring authUrl =
        L"https://accounts.google.com/o/oauth2/v2/auth?client_id=" + CLIENT_ID +
        L"&redirect_uri=" + redirect +
        L"&response_type=code&scope=https://www.googleapis.com/auth/gmail.send"
        L"&access_type=offline&prompt=consent";

    std::wcout << L"Opening your browser to sign in with Google...\n";
    ShellExecuteW(NULL, L"open", authUrl.c_str(), NULL, NULL, SW_SHOWNORMAL);

    std::wcout << L"Waiting for you to finish signing in...\n";
    std::string code = waitForAuthCode();
    if (code.empty())
    {
        std::cerr << "Did not receive a sign-in code.\n";
        return 1;
    }

    // Exchange the code for an access token
    std::ostringstream body;
    body << "code=" << code
         << "&client_id=" << std::string(CLIENT_ID.begin(), CLIENT_ID.end())
         << "&client_secret=" << std::string(CLIENT_SECRET.begin(), CLIENT_SECRET.end())
         << "&redirect_uri=http://localhost:" << LOCAL_PORT << "/"
         << "&grant_type=authorization_code";

    std::string tokenResp = httpsPost(L"oauth2.googleapis.com", L"/token",
                                      L"Content-Type: application/x-www-form-urlencoded\r\n", body.str());
    std::string accessToken = jsonField(tokenResp, "access_token");
    if (accessToken.empty())
    {
        std::cerr << "Sign-in failed. Response from Google:\n"
                  << tokenResp << "\n";
        return 1;
    }
    std::wcout << L"Signed in.\n";

    std::string to, subject, line, mbody;
    std::cout << "To: ";
    std::getline(std::cin, to);
    std::cout << "Subject: ";
    std::getline(std::cin, subject);
    std::cout << "Message (type a single . on a new line to finish):\n";
    while (std::getline(std::cin, line) && line != ".")
        mbody += line + "\r\n";

    std::string rfc822 = "To: " + to + "\r\nSubject: " + subject +
                         "\r\nContent-Type: text/plain; charset=UTF-8\r\n\r\n" + mbody;
    std::string raw = base64(rfc822, true);

    std::string sendBody = "{\"raw\":\"" + raw + "\"}";
    std::wstring headers = L"Content-Type: application/json\r\n"
                           L"Authorization: Bearer " +
                           toWide(accessToken) + L"\r\n";
    std::string sendResp = httpsPost(L"gmail.googleapis.com",
                                     L"/gmail/v1/users/me/messages/send", headers, sendBody);

    if (sendResp.find("\"id\"") != std::string::npos)
    {
        std::cout << "Email sent.\n";
    }
    else
    {
        std::cerr << "Send failed. Response from Gmail:\n"
                  << sendResp << "\n";
        return 1;
    }
    return 0;
}
