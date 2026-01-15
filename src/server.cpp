#include <iostream>
#include <thread>
#include <vector>
#include <mutex>
#include <algorithm>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <csignal>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include "fileio.h"

std::vector<int> active_clients;
std::mutex clients_mutex;
volatile bool server_running = true;

void signal_handler(int sig) {
    server_running = false;
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (int fd : active_clients) {
        shutdown(fd, SHUT_RDWR);
        close(fd);
    }
    active_clients.clear();
}

void handle_client(int client_fd) {
    {
        std::lock_guard<std::mutex> lock(clients_mutex);
        active_clients.push_back(client_fd);
    }

    char cmd[9] = {0};
    if (recv(client_fd, cmd, 8, 0) > 0) {
        bool is_download = (strncmp(cmd, "DOWNLOAD", 8) == 0);
        bool is_upload = (strncmp(cmd, "UPLOAD", 8) == 0);

        if (is_download || is_upload) {
            size_t path_len;
            if (recv(client_fd, &path_len, sizeof(path_len), 0) > 0) {
                std::vector<char> path_buf(path_len);
                if (recv(client_fd, path_buf.data(), path_len, 0) > 0) {
                    std::string file_path(path_buf.data(), path_len);

                    if (!file_path.empty() && file_path[0] == '/' && file_path.find("..") == std::string::npos) {

                        if (is_download) {
                            if (file_exists(file_path.c_str())) {
                                size_t file_size = get_file_size(file_path.c_str());
                                send(client_fd, &file_size, sizeof(file_size), 0);

                                const size_t BUF = 4096;
                                std::vector<char> buf(BUF);
                                size_t total = 0;

                                while (total < file_size && server_running) {
                                    size_t to_read = std::min(BUF, file_size - total);
                                    if (!read_file_chunk(file_path.c_str(), total, buf.data(), to_read)) break;
                                    send(client_fd, buf.data(), to_read, 0);
                                    total += to_read;
                                }
                            }
                        } else if (is_upload) {
                            size_t file_size;
                            if (recv(client_fd, &file_size, sizeof(file_size), 0) > 0) {
                                std::string tmp_path = file_path + ".tmp";
                                if (create_empty_file(tmp_path.c_str())) {
                                    const size_t BUF = 4096;
                                    std::vector<char> buf(BUF);
                                    size_t total = 0;
                                    bool success = true;

                                    while (total < file_size && server_running) {
                                        size_t to_recv = std::min(BUF, file_size - total);
                                        ssize_t n = recv(client_fd, buf.data(), to_recv, 0);
                                        if (n <= 0) {
                                            success = false;
                                            break;
                                        }
                                        if (!write_file_chunk(tmp_path.c_str(), buf.data(), n, 1)) {
                                            success = false;
                                            break;
                                        }
                                        total += n;
                                    }

                                    if (success && total == file_size) {
                                        if (std::filesystem::exists(file_path)) {
                                            remove_file(file_path.c_str());
                                        }
                                        if (rename(tmp_path.c_str(), file_path.c_str()) != 0) {
                                            success = false;
                                        }
                                    }

                                    if (!success) {
                                        remove_file(tmp_path.c_str());
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    {
        std::lock_guard<std::mutex> lock(clients_mutex);
        active_clients.erase(
            std::remove(active_clients.begin(), active_clients.end(), client_fd),
            active_clients.end()
        );
    }
    close(client_fd);
}

int main(int argc, char* argv[]) {
    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    int port = 8080;
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "-p" && i + 1 < argc)
            port = std::atoi(argv[i + 1]);

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd == -1) { perror("socket"); return 1; }

    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 10) < 0) {
        perror("listen");
        close(server_fd);
        return 1;
    }

    std::cout << "[Server] Listening on port " << port << "...\n";

    while (server_running) {
        struct sockaddr_in client_addr;
        socklen_t len = sizeof(client_addr);
        int fd = accept(server_fd, (struct sockaddr*)&client_addr, &len);
        if (fd >= 0) {
            std::thread(handle_client, fd).detach();
        }
    }

    close(server_fd);
    std::cout << "[Server] Shutdown complete.\n";
    return 0;
}