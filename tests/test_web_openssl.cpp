// The web connection of the builds without WinHTTP (src/net/web_openssl.cpp) against a server in this
// program that answers in every way a real one may. Encrypted lines need a certificate: checked by hand,
#include "test_framework.h"

#if !defined(_WIN32) && GOC_MULTIPLAYER

#include <arpa/inet.h>
#include <netinet/in.h>
#include <openssl/evp.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "net/web.h"

namespace {

using goc::net::Web;
using goc::net::WebEvent;
using Kind = WebEvent::Kind;

// Takes one caller after the other and lets `talk` answer.
struct Server {
    int fd = -1;
    std::uint16_t port = 0;
    std::atomic<bool> stop = false;
    std::thread t;

    explicit Server(std::function<void(int, const std::string&)> talk) {
        fd = ::socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t n = sizeof a;
        if (::bind(fd, reinterpret_cast<sockaddr*>(&a), n) != 0 || ::listen(fd, 8) != 0 ||
            ::getsockname(fd, reinterpret_cast<sockaddr*>(&a), &n) != 0) return;
        port = ntohs(a.sin_port);
        t = std::thread([this, talk = std::move(talk)] {
            for (;;) {
                const int c = ::accept(fd, nullptr, nullptr);
                if (c < 0 || stop) { if (c >= 0) ::close(c); return; }
#ifdef SO_NOSIGPIPE   // macOS
                const int quiet = 1;
                ::setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &quiet, sizeof quiet);
#endif
                std::string head;
                char b;
                while (!head.ends_with("\r\n\r\n") && ::recv(c, &b, 1, 0) == 1) head += b;
                talk(c, head);
                ::close(c);
            }
        });
    }
    ~Server() {
        stop = true;
        // A last caller ends the wait in accept: shutdown() does that on Linux only.
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        a.sin_port = htons(static_cast<std::uint16_t>(port));
        const int last = ::socket(AF_INET, SOCK_STREAM, 0);
        (void)::connect(last, reinterpret_cast<const sockaddr*>(&a), sizeof a);
        if (t.joinable()) t.join();
        ::close(last);
        ::close(fd);
    }
};

#ifdef MSG_NOSIGNAL
constexpr int kQuiet = MSG_NOSIGNAL;
#else
constexpr int kQuiet = 0;   // an older macOS: SO_NOSIGPIPE above
#endif
void say(int c, std::string_view text, std::size_t at_once = 1 << 20) {
    while (!text.empty()) {
        const ssize_t n = ::send(c, text.data(), std::min(at_once, text.size()), kQuiet);
        if (n <= 0) return;
        text.remove_prefix(static_cast<std::size_t>(n));
        if (at_once < 100) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

// Events of `web` until there are `n` of them, or the time is up.
std::vector<WebEvent> wait_for(Web& web, std::size_t n, int ms = 6000) {
    std::vector<WebEvent> got;
    for (int i = 0; i < ms / 5 && got.size() < n; ++i) {
        web.poll(got);
        if (got.size() < n) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return got;
}

std::string frame(unsigned first, std::string_view body) {
    std::string f(1, static_cast<char>(first));
    if (body.size() < 126) f += static_cast<char>(body.size());
    else { f += static_cast<char>(126); f += static_cast<char>(body.size() >> 8); f += static_cast<char>(body.size() & 255); }
    return f + std::string(body);
}

// One whole frame of the game's, unmasked; the first byte goes to `op`.
std::string hear(int c, unsigned& op) {
    const auto byte = [c] { unsigned char b = 0; return ::recv(c, &b, 1, 0) == 1 ? static_cast<unsigned>(b) : 0u; };
    op = byte();
    std::size_t n = byte();
    if ((n & 0x80u) == 0) return "not masked";
    n &= 127u;
    if (const int wide = n == 126 ? 2 : n == 127 ? 8 : 0; wide != 0) {
        n = 0;
        for (int i = 0; i < wide; ++i) n = n << 8 | byte();
    }
    unsigned mask[4];
    for (unsigned& m : mask) m = byte();
    std::string s;
    for (std::size_t i = 0; i < n; ++i) s += static_cast<char>(byte() ^ mask[i % 4]);
    return s;
}

std::string upgrade(const std::string& head) {
    const std::string name = "Sec-WebSocket-Key: ";
    const std::size_t at = head.find(name) + name.size();
    const std::string text = head.substr(at, head.find("\r\n", at) - at) + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    unsigned char hash[EVP_MAX_MD_SIZE], b64[64];
    unsigned n = 0;
    EVP_Digest(text.data(), text.size(), hash, &n, EVP_sha1(), nullptr);
    EVP_EncodeBlock(b64, hash, static_cast<int>(n));
    return "HTTP/1.1 101 Switching Protocols\r\nupgrade: WebSocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " +
           std::string(reinterpret_cast<char*>(b64)) + "\r\n\r\n";
}

}  // namespace

GOC_TEST(cg16_26_answers_in_every_shape) {
    const std::string big(Web::kMaxReply, 'x');
    std::string asked, plain;
    Server s([&](int c, const std::string& head) {
        const std::string path = head.substr(head.find(' ') + 1, head.find(" HTTP/") - head.find(' ') - 1);
        if (path == "/plain") plain = head;
        if (path == "/plain") say(c, "HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhellomore than it said");
        if (path == "/crumbs") say(c, "HTTP/1.1 404 Not Found\r\ncontent-length:  4 \r\n\r\ngone", 1);
        if (path == "/chunks") say(c, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n4;a=b\r\nWiki\r\nA\r\n0123456789\r\n0\r\n\r\n", 3);
        if (path == "/to_the_end") say(c, "HTTP/1.1 200 OK\r\n\r\nall of it");
        if (path == "/continue") say(c, "HTTP/1.1 100 Continue\r\n\r\nHTTP/1.1 201 Created\r\nContent-Length: 0\r\n\r\n");
        if (path == "/nothing") say(c, "HTTP/1.1 204 No Content\r\n\r\n");
        if (path == "/largest") say(c, "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(big.size()) + "\r\n\r\n" + big);
        // Not usable:
        if (path == "/cut") say(c, "HTTP/1.1 200 OK\r\nContent-Length: 50\r\n\r\nhalf");
        if (path == "/cut_chunk") say(c, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhel");
        if (path == "/too_large") say(c, "HTTP/1.1 200 OK\r\nContent-Length: 1048577\r\n\r\n");
        if (path == "/too_long") say(c, "HTTP/1.1 200 OK\r\n\r\n" + big + "y");
        if (path == "/huge_chunk") say(c, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nffffffffffffffff\r\n");
        if (path == "/bad_length") say(c, "HTTP/1.1 200 OK\r\nContent-Length: -1\r\n\r\n");
        if (path == "/nonsense") say(c, "SSH-2.0-OpenSSH\r\n\r\n");
        if (path == "/post") {
            asked = head;
            char b[16]{};
            const ssize_t n = ::recv(c, b, 7, MSG_WAITALL);
            say(c, "HTTP/1.1 200 OK\r\nContent-Length: 7\r\n\r\n" + std::string(b, n > 0 ? static_cast<std::size_t>(n) : 0));
        }
    });
    const auto web = goc::net::make_web({"127.0.0.1", s.port, false}, "OpenGangsters-test");
    EXPECT(web != nullptr);
    if (!web) return;
    int id = 0;
    const auto ask = [&](const char* path, const std::string& body = {}) {
        web->request(++id, {path, {{"apikey", "k1"}, {"Accept", "text/plain"}}, body});
        const auto got = wait_for(*web, 1);
        EXPECT(got.size() == 1 && got[0].kind == Kind::reply && got[0].id == id);
        return got.empty() ? WebEvent{} : got[0];
    };
    const auto gives = [&](const char* path, long status, std::string_view text) {
        const WebEvent e = ask(path);
        if (e.status != status || e.text != text) std::printf("  %s: %ld, %zu bytes\n", path, e.status, e.text.size());
        EXPECT(e.status == status && e.text == text);
    };
    gives("/plain", 200, "hello");
    gives("/crumbs", 404, "gone");
    gives("/chunks", 200, "Wiki0123456789");
    gives("/to_the_end", 200, "all of it");
    gives("/continue", 201, "");
    gives("/nothing", 204, "");
    gives("/largest", 200, big);
    for (const char* path : {"/cut", "/cut_chunk", "/too_large", "/too_long", "/huge_chunk", "/bad_length", "/nonsense", "/hangs_up"})
        gives(path, 0, "");
    EXPECT(plain.starts_with("GET /plain HTTP/1.1\r\nHost: 127.0.0.1:") && plain.find("\r\nAccept: text/plain\r\n") != std::string::npos &&
           plain.find("*/*") == std::string::npos && plain.find("Content-Length") == std::string::npos);
    EXPECT(ask("/post", "a=1&b=2").text == "a=1&b=2");
    EXPECT(asked.starts_with("POST /post HTTP/1.1\r\n") && asked.find("\r\nContent-Length: 7\r\n") != std::string::npos &&
           asked.find("\r\napikey: k1\r\n") != std::string::npos && asked.find("\r\nUser-Agent: OpenGangsters-test\r\n") != std::string::npos);
}

GOC_TEST(cg16_26_a_socket_in_every_shape) {
    std::string pong, first, second, third, wide(300, 'w');
    unsigned op_pong = 0, op1 = 0, op2 = 0, op3 = 0, op_close = 0;
    Server s([&](int c, const std::string& head) {
        if (head.starts_with("GET /wrong ")) return say(c, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nSec-WebSocket-Accept: bm8=\r\n\r\n");
        if (head.starts_with("GET /refused ")) return say(c, "HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\n\r\n");
        if (head.starts_with("GET /masked ")) return say(c, upgrade(head) + "\x81\x81" "abcd" "e");
        if (head.starts_with("GET /too_large ")) return say(c, upgrade(head) + std::string("\x81\x7F\0\0\0\0\0\x20\0\0", 10));
        // The first message comes with the answer itself, in crumbs.
        say(c, upgrade(head) + frame(0x81, "one"), 7);
        say(c, frame(0x01, "tw") + frame(0x89, "are you there") + frame(0x80, "o"), 2);   // a ping between two halves
        say(c, frame(0x82, "binary, not for us") + frame(0x81, wide));
        pong = hear(c, op_pong);
        first = hear(c, op1);
        second = hear(c, op2);
        third = hear(c, op3);
        say(c, frame(0x81, "got all"));
        (void)hear(c, op_close);
    });
    const auto web = goc::net::make_web({"127.0.0.1", s.port, false}, "OpenGangsters-test");
    EXPECT(web != nullptr);
    if (!web) return;
    web->open_socket(1, "/socket");
    web->send_text("too early");   // before it is open: dropped, as on Windows
    auto got = wait_for(*web, 4);
    EXPECT(got.size() == 4 && got[0].kind == Kind::socket_open && got[1].text == "one" && got[2].text == "two" && got[3].text == wide);
    const std::string long_text(70000, 'l'), mid(1000, 'm');
    web->send_text("{\"a\":1}");
    web->send_text(mid);
    web->send_text(long_text);
    got = wait_for(*web, 1);
    EXPECT(got.size() == 1 && got[0].text == "got all" && got[0].id == 1);
    EXPECT(op_pong == 0x8A && pong == "are you there" && op1 == 0x81 && first == "{\"a\":1}" && op2 == 0x81 && second == mid && op3 == 0x81 && third == long_text);
    web->close_socket();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    EXPECT(op_close == 0x88);
    EXPECT(wait_for(*web, 1, 100).empty());   // closed by us: no event
    int id = 1;
    for (const char* path : {"/wrong", "/refused"}) {
        web->open_socket(++id, path);
        got = wait_for(*web, 1);
        EXPECT(got.size() == 1 && got[0].kind == Kind::socket_closed && got[0].id == id);
    }
    for (const char* path : {"/masked", "/too_large"}) {
        web->open_socket(++id, path);
        got = wait_for(*web, 2);
        EXPECT(got.size() == 2 && got[0].kind == Kind::socket_open && got[1].kind == Kind::socket_closed && got[1].id == id);
    }
}

#endif
