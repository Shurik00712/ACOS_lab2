#include "socket_utils.hpp"

using namespace std;

namespace socket_utils {

int create_tcp_socket() {
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        throw system_error(errno, generic_category(), "socket()");
    }
    return fd;
}



sockaddr_in make_address(const string& ip, uint16_t port) {
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);

    const int result = inet_pton(AF_INET, ip.c_str(), &address.sin_addr);
    if (result == 0) {
        throw invalid_argument("Invalid IPv4 address: " + ip);
    }
    if (result == -1) {
        throw system_error(errno, generic_category(), "inet_pton()");
    }
    return address;
}

void set_reuse_address(int socket_fd) {
    const int enabled = 1;
    if (setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR,
                     &enabled, sizeof(enabled)) == -1) {
        throw system_error(errno, generic_category(),
                                "setsockopt(SO_REUSEADDR)");
    }
}

void bind_socket(int socket_fd, const sockaddr_in& address) {
    if (bind(socket_fd, reinterpret_cast<const sockaddr*>(&address),
               sizeof(address)) == -1) {
        throw system_error(errno, generic_category(), "bind()");
    }
}

void listen_socket(int socket_fd, int backlog) {
    if (listen(socket_fd, backlog) == -1) {
        throw system_error(errno, generic_category(), "listen()");
    }
}

int accept_client(int server_fd) {
    for (;;) {
        const int client_fd = accept(server_fd, nullptr, nullptr);
        if (client_fd >= 0) {
            return client_fd;
        }
        if (errno == EINTR) {
            continue;
        }
        throw system_error(errno, generic_category(), "accept()");
    }
}

void connect_socket(int socket_fd, const sockaddr_in& address) {
    if (connect(socket_fd, reinterpret_cast<const sockaddr*>(&address),
                  sizeof(address)) == -1) {
        throw system_error(errno, generic_category(), "connect()");
    }
}

vector<string> split_by_newline(const string& blob) {
    vector<string> lines;
    istringstream stream(blob);
    string line;

    while (getline(stream, line)) {
        lines.push_back(line);
    }

    return lines;
}
void send_frame(int fd, const std::string& payload) {
    const std::string header = std::to_string(payload.size()) + "\n";
    send_all(fd, header);  
    send_all(fd, payload);
}

bool receive_frame(int fd, std::string& payload, size_t max_size) {
    std::string header;
    if (!receive_line(fd, header, 32))  return false;                   

    size_t n = 0;
    try {
        n = std::stoul(header);
    } catch (const std::exception&) {
        throw std::runtime_error("Malformed frame length: " + header);
    }
    if (n > max_size)
        throw std::length_error("Frame too large: " + std::to_string(n));

    payload.assign(n, '\0');
    size_t got = 0;
    while (got < n) {
        const ssize_t c = recv(fd, payload.data() + got, n - got, 0);
        if (c == -1) {
            if (errno == EINTR) continue;
            throw std::system_error(errno, std::generic_category(), "recv()");
        }
        if (c == 0)
            throw std::runtime_error("Peer closed mid-frame");
        got += static_cast<size_t>(c);
    }
    return true;
}

void send_all(int socket_fd, const string& payload) {
    size_t sent = 0;
    while (sent < payload.size()) {
        const ssize_t count = send(socket_fd, payload.data()+ sent,
                                     payload.size() - sent, MSG_NOSIGNAL);
        if (count == -1) {
            if (errno == EINTR) {
                continue;
            }
            throw system_error(errno, generic_category(), "send()");
        }
        if (count == 0) {
            throw runtime_error("send() returned 0 before all bytes were sent");
        }
        sent += static_cast<size_t>(count);
    }
}

bool receive_line(int socket_fd, string& line, size_t max_size) {
    line.clear();

    for (;;) {
        char ch = '\0';
        const ssize_t count = recv(socket_fd, &ch, 1, 0);

        if (count == -1) {
            if (errno == EINTR) {
                continue;
            }
            throw system_error(errno, generic_category(), "recv()");
        }

        if (count == 0) {
            if (line.empty()) {
                return false; 
            }
            throw runtime_error("Peer closed connection in the middle of a message");
        }

        if (ch == '\n') {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            return true;
        }

        if (line.size() >= max_size) {
            throw length_error("Received message is too long");
        }
        line.push_back(ch);
    }
}

void close_socket(int& socket_fd) noexcept {
    if (socket_fd != -1) {
        close(socket_fd);
        socket_fd = -1;
    }
}

}
