#include <iostream>
#include <string>
#include <vector>
#include <cstdlib>
#include <csignal>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <dlfcn.h>
#include "fileio.h"

volatile bool interrupted = false;

void signal_handler(int sig) {
    interrupted = true;
}

typedef void (*progress_func_t)(size_t, size_t);

std::string get_arg(const std::string& flag, int argc, char* argv[]) {
    for (int i = 1; i < argc - 1; ++i)
        if (argv[i] == flag) return argv[i + 1];
    return "";
}

int main(int argc, char* argv[]) {
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    int port = 8080;
    size_t chunk_size = 4096;

    std::string src_arg = get_arg("-src", argc, argv);
    std::string dst_arg = get_arg("-dst", argc, argv);

    if (src_arg.empty() || dst_arg.empty()) {
        std::cerr << "Usage:\n"
                  << "Download: client_app -src IP:remote -dst local\n"
                  << "Upload:   client_app -src local -dst IP:remote\n";
        return 1;
    }

    if (!get_arg("-p", argc, argv).empty())
        port = std::atoi(get_arg("-p", argc, argv).c_str());
    if (!get_arg("-chunk", argc, argv).empty())
        chunk_size = std::atol(get_arg("-chunk", argc, argv).c_str());

    bool is_download = (src_arg.find(':') != std::string::npos);
    std::string ip, remote_path, local_path;

    if (is_download) {
        size_t pos = src_arg.find(':');
        ip = src_arg.substr(0, pos);
        remote_path = src_arg.substr(pos + 1);
        local_path = dst_arg;
    } else {
        local_path = src_arg;
        size_t pos = dst_arg.find(':');
        if (pos == std::string::npos) { std::cerr << "Invalid -dst\n"; return 1; }
        ip = dst_arg.substr(0, pos);
        remote_path = dst_arg.substr(pos + 1);
    }

    int sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) { perror("socket"); return 1; }

    struct sockaddr_in serv_addr{};
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(port);
    if (inet_pton(AF_INET, ip.c_str(), &serv_addr.sin_addr) <= 0) {
        std::cerr << "Invalid IP: " << ip << "\n";
        close(sockfd);
        return 1;
    }

    if (connect(sockfd, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        perror("connect");
        close(sockfd);
        return 1;
    }

    void* handle = dlopen("./progress.so", RTLD_LAZY);
    if (!handle) {
        std::cerr << "Cannot load progress.so\n";
        close(sockfd);
        return 1;
    }
    progress_func_t print_progress = (progress_func_t)dlsym(handle, "print_progress");
    if (!print_progress) {
        std::cerr << "Symbol not found\n";
        dlclose(handle);
        close(sockfd);
        return 1;
    }

    std::string command = is_download ? "DOWNLOAD" : "UPLOAD";
    send(sockfd, command.c_str(), 8, 0);

    if (is_download) {
        size_t path_len = remote_path.size();
        send(sockfd, &path_len, sizeof(path_len), 0);
        send(sockfd, remote_path.c_str(), path_len, 0);

        size_t file_size;
        if (recv(sockfd, &file_size, sizeof(file_size), 0) <= 0) {
            std::cerr << "No file size\n";
            dlclose(handle);
            close(sockfd);
            return 1;
        }

        if (!create_empty_file(local_path.c_str())) {
            std::cerr << "Cannot create file\n";
            dlclose(handle);
            close(sockfd);
            return 1;
        }

        std::vector<char> buffer(chunk_size);
        size_t total = 0;

        while (total < file_size && !interrupted) {
            size_t to_recv = std::min(chunk_size, file_size - total);
            ssize_t n = recv(sockfd, buffer.data(), to_recv, 0);
            if (n <= 0) break;
            if (!write_file_chunk(local_path.c_str(), buffer.data(), n, 1)) break;
            total += n;
            print_progress(total, file_size);
        }

        dlclose(handle);
        close(sockfd);

        if (interrupted || total != file_size) {
            remove_file(local_path.c_str());
            std::cerr << "Incomplete — file deleted.\n";
            return 1;
        } else {
            std::cout << "Saved successfully.\n";
            return 0;
        }

    } else {
        if (!file_exists(local_path.c_str())) {
            std::cerr << "Local file not found\n";
            dlclose(handle);
            close(sockfd);
            return 1;
        }
        size_t file_size = get_file_size(local_path.c_str());

        size_t path_len = remote_path.size();
        send(sockfd, &path_len, sizeof(path_len), 0);
        send(sockfd, remote_path.c_str(), path_len, 0);
        send(sockfd, &file_size, sizeof(file_size), 0);

        std::vector<char> buffer(chunk_size);
        size_t total = 0;

        while (total < file_size && !interrupted) {
            size_t to_read = std::min(chunk_size, file_size - total);
            if (!read_file_chunk(local_path.c_str(), total, buffer.data(), to_read)) break;
            ssize_t sent = send(sockfd, buffer.data(), to_read, 0);
            if (sent <= 0) break;
            total += sent;
            print_progress(total, file_size);
        }

        dlclose(handle);
        close(sockfd);

        if (interrupted || total != file_size) {
            std::cerr << "Upload incomplete.\n";
            return 1;
        } else {
            std::cout << "Upload successful.\n";
            return 0;
        }
    }
}