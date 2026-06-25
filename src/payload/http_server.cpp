// http_server.cpp — minimal real HTTP server on port 2904 (Winsock, no external lib)

#include <winsock2.h>
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>

extern int card_login (const std::string& card, char* out_msg);
extern int card_unbind(const std::string& card, char* out_msg);
extern int card_query (const std::string& card, char* out_msg);

static std::string json_resp(bool ok, const char* msg) {
    char buf[1200];
    std::snprintf(buf, sizeof(buf),
        "{\"success\":%s,\"message\":\"%s\"}", ok ? "true" : "false", msg ? msg : "");
    return buf;
}

// Parse value of a query-string or POST-body key
static std::string parse_param(const std::string& body, const char* key) {
    std::string k = std::string(key) + "=";
    auto pos = body.find(k);
    if (pos == std::string::npos) return {};
    pos += k.size();
    auto end = body.find('&', pos);
    return body.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
}

// Send a full HTTP response
static void http_send(SOCKET s, int code, const std::string& body) {
    char hdr[256];
    std::snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 %d OK\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %d\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Connection: close\r\n\r\n",
        code, (int)body.size());
    send(s, hdr, (int)strlen(hdr), 0);
    send(s, body.c_str(), (int)body.size(), 0);
}

static void handle_client(SOCKET s) {
    char buf[4096] = {};
    int n = recv(s, buf, sizeof(buf) - 1, 0);
    if (n <= 0) { closesocket(s); return; }

    std::string req(buf, n);

    // Extract method + path from first line
    auto line_end = req.find("\r\n");
    std::string first_line = req.substr(0, line_end);
    std::string method, path;
    {
        auto sp1 = first_line.find(' ');
        auto sp2 = first_line.find(' ', sp1 + 1);
        method = first_line.substr(0, sp1);
        path   = first_line.substr(sp1 + 1, sp2 - sp1 - 1);
    }

    // Handle CORS preflight
    if (method == "OPTIONS") {
        const char* cors =
            "HTTP/1.1 200 OK\r\n"
            "Access-Control-Allow-Origin: *\r\n"
            "Access-Control-Allow-Methods: POST, GET, OPTIONS\r\n"
            "Access-Control-Allow-Headers: Content-Type\r\n"
            "Content-Length: 0\r\n\r\n";
        send(s, cors, (int)strlen(cors), 0);
        closesocket(s); return;
    }

    // GET / — serve a simple HTML UI
    if (method == "GET" && (path == "/" || path.empty())) {
        const char* html =
            "<html><body>"
            "<h2>VLH Control</h2>"
            "<form onsubmit=\"event.preventDefault();fetch('/login',{method:'POST',"
            "headers:{'Content-Type':'application/x-www-form-urlencoded'},"
            "body:'card='+document.getElementById('c').value})"
            ".then(r=>r.json()).then(d=>alert(d.message))\">"
            "Card: <input id='c'><button>Login</button></form>"
            "</body></html>";
        char hdr[256];
        std::snprintf(hdr, sizeof(hdr),
            "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n"
            "Content-Length: %d\r\nConnection: close\r\n\r\n", (int)strlen(html));
        send(s, hdr, (int)strlen(hdr), 0);
        send(s, html, (int)strlen(html), 0);
        closesocket(s); return;
    }

    // Extract POST body (after \r\n\r\n)
    std::string body;
    auto body_pos = req.find("\r\n\r\n");
    if (body_pos != std::string::npos) body = req.substr(body_pos + 4);
    // Also check query string in path
    auto qpos = path.find('?');
    if (qpos != std::string::npos) { body += "&" + path.substr(qpos + 1); path = path.substr(0, qpos); }

    char msg[1024] = {};

    if (path == "/login") {
        std::string card = parse_param(body, "card");
        bool ok = card_login(card, msg) != 0;
        http_send(s, 200, json_resp(ok, msg));
    } else if (path == "/query") {
        std::string card = parse_param(body, "card");
        bool ok = card_query(card, msg) != 0;
        http_send(s, 200, json_resp(ok, msg));
    } else if (path == "/unbind") {
        std::string card = parse_param(body, "card");
        bool ok = card_unbind(card, msg) != 0;
        http_send(s, 200, json_resp(ok, msg));
    } else {
        http_send(s, 404, "{\"code\":404,\"msg\":\"not found\"}");
    }

    closesocket(s);
}

static DWORD WINAPI ClientThread(LPVOID p) {
    handle_client(static_cast<SOCKET>(reinterpret_cast<uintptr_t>(p)));
    return 0;
}

void payload_http_server_main(std::uint64_t) {
    DeleteFileA("7win");

    // Open browser
    {
        char cmd[] = "cmd.exe /c start \"\" \"http://127.0.0.1:2904\"";
        STARTUPINFOA si{}; si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (CreateProcessA(nullptr, cmd, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
        }
    }

    WSADATA wsa;
    WSAStartup(MAKEWORD(2,2), &wsa);

    SOCKET srv = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family      = AF_INET;
    addr.sin_port        = htons(2904);
    addr.sin_addr.s_addr = INADDR_ANY;

    bind(srv, (sockaddr*)&addr, sizeof(addr));
    listen(srv, SOMAXCONN);

    for (;;) {
        SOCKET client = accept(srv, nullptr, nullptr);
        if (client == INVALID_SOCKET) continue;
        DWORD tid;
        CloseHandle(CreateThread(nullptr, 0, ClientThread,
            reinterpret_cast<LPVOID>(static_cast<uintptr_t>(client)), 0, &tid));
    }
}
