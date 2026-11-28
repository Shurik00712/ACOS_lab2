#include "socket_utils.hpp"
#include "states.hpp"
#include "protocol.hpp"
#include <cstdio>
#include <iostream>

using namespace std;


struct Client {
    public:
        Client(string ip_addr, uint16_t port_num)
            : ip(move(ip_addr)), port(port_num), addr(socket_utils::make_address(ip, port)) {}
        ~Client() { socket_utils::close_socket(socket_fd); }
        Client(const Client&)            = delete;
        Client& operator=(const Client&) = delete;
        void connect_to_server() {
            if (socket_fd != -1)
                throw logic_error("connect_to_server called twice");
            socket_fd = socket_utils::create_tcp_socket();
            change_state(ClientState::Connecting);
            
            try {
                socket_utils::connect_socket(socket_fd, addr);
            } catch (...) {
                change_state(ClientState::Error);
                throw;
            }

            change_state(ClientState::Connected);
            fprintf(stderr, "[CLIENT] Connected to %s:%u\n",
                        ip.c_str(), static_cast<unsigned>(port));
        }

        void send_msg(const string& msg) {
            if (state != ClientState::Connected && state != ClientState::Processing)
                throw logic_error("Client is not ready to send a message");  
            change_state(ClientState::Sending);
            try { socket_utils::send_frame(socket_fd, msg); }
            catch (const exception&) { change_state(ClientState::Error); throw; }
            change_state(ClientState::Waiting);
        }

        string recv_msg() {
            if (state != ClientState::Waiting)
                throw logic_error("Client is not waiting for a response");   
            string msg;
            try {
                if (socket_utils::receive_frame(socket_fd, msg, protocol::kMaxMessageSize)) {
                    change_state(ClientState::Processing);
                    return msg;
                }
            } catch (const exception&) { change_state(ClientState::Error); throw; }
            change_state(ClientState::Closed);
            throw runtime_error("Server closed the connection");
        }

        vector<string> request_history() {
            send_msg(protocol::kHistory);       
            string blob = recv_msg();        
            return socket_utils::split_by_newline(blob);
        }
    private:
        void change_state(ClientState next) {
            if (!is_valid_transition(state, next))
                throw logic_error(string("invalid client state transition ") + to_string(state) + " -> " + to_string(next));
            state = next;
        }
        int socket_fd = -1;
        string ip;
        uint16_t port = 0;
        sockaddr_in addr{};
        ClientState state = ClientState::Start;

};

static uint16_t parse_port(const char* text) {
    size_t pos = 0;
    const unsigned long value = stoul(text, &pos);
    if (text[pos] != '\0' || value == 0 || value > 65535) {
        throw invalid_argument("Port must be an integer from 1 to 65535");
    }
    return static_cast<uint16_t>(value);
}

int main(int argc, char** argv) {
    const string ip   = (argc > 1) ? argv[1] : "127.0.0.1";
    const uint16_t    port = (argc > 2) ? parse_port(argv[2]) : 8080;

    try {
        Client c(ip, port);
        c.connect_to_server();

        string line;
        while (getline(cin, line)) {
            if (line.empty()) continue;

            if (line == protocol::kHistory) {
                auto entries = c.request_history();
                if (entries.empty())
                    printf("[CLIENT] (history is empty)\n");
                for (const auto& e : entries)
                    printf("[HIST] %s\n", e.c_str());
                continue;
            }

            if (line == protocol::kQuit) {
                c.send_msg(protocol::kQuit);
                printf("[CLIENT] %s\n", c.recv_msg().c_str());
                break;
            }

            c.send_msg(line);                            
            printf("[CLIENT] %s\n", c.recv_msg().c_str());
        }
    } catch (const exception& e) {
        fprintf(stderr, "[CLIENT] failed: %s\n", e.what());
        return 1;
    }
    return 0;
}