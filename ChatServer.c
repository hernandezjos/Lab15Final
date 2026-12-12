
/**********************************************
* @file: ChatServer.c
* @author: Joey Hernandez
* @date: 12/11/26
* @brief: TCP chat server for Lab 15 Final
*
* compile: make file
*
***********************************************/

#define _DEFAULT_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <poll.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <unistd.h>

#define SERVER_PORT 4321
#define BUFLEN 256
#define MAX_CLIENTS 10
#define USERNAME_LEN 32
#define LOG_FILE "chat.log"

// accounts struct reworked for chat clients
typedef struct {
    int socket;
    char username[USERNAME_LEN];
} ChatClient;

static ChatClient clients[MAX_CLIENTS];


static int server_init(void);
static void show_network_addresses(void);
static int send_msg(int sock, const char *msg);
static int recv_msg(int sock, char *buf);
static void broadcast_message(const char *message, int except_socket);
static void disconnect_client(int index);
static void log_message(const char *message);
static void get_timestamp(char *out, size_t size);

int main(void) {
    // prevent server from closing
    signal(SIGPIPE, SIG_IGN);

    int listen_sock = server_init();

    if (listen_sock < 0) {
        return 1;
    }

    // Display the computer's available network addresses
    show_network_addresses();

    // Initialize all client slots as unused
    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].socket = -1;
        clients[i].username[0] = '\0';
    }

    int running = 1;

    // server main loop
    while (running) {
        struct pollfd pollfds[MAX_CLIENTS + 1];

        // check listen socket
        pollfds[0].fd = listen_sock;
        pollfds[0].events = POLLIN;
        pollfds[0].revents = 0;

        // check all clients until max clients 
        for (int i = 0; i < MAX_CLIENTS; i++) {
            pollfds[i + 1].fd = clients[i].socket;
            pollfds[i + 1].events = POLLIN;
            pollfds[i + 1].revents = 0;
        }

        int activity = poll(pollfds, MAX_CLIENTS + 1, -1);

        if (activity < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll failed");
            break;
        }

        // Check for new client connections
        if (pollfds[0].revents & POLLIN) {
            struct sockaddr_in client_addr;
            socklen_t len = sizeof(client_addr);
                int csock = accept(listen_sock, (struct sockaddr *)&client_addr, &len);
            if (csock < 0) {
                perror("accept failed");
            } else {
                int slot = -1;
                for (int i = 0; i < MAX_CLIENTS; i++) {
                    if (clients[i].socket == -1) {
                        slot = i;
                        break;
                    }
                }

                if (slot == -1) {
                    send_msg(csock, "Chat server is full. Try again later.");
                    close(csock);
                } else {
                    clients[slot].socket = csock;
                    clients[slot].username[0] = '\0';
                    printf("New connection from %s port %d\n", inet_ntoa(client_addr.sin_addr), ntohs(client_addr.sin_port));
                }
            }
        }

        // check for messages 
        for (int i = 0; i < MAX_CLIENTS; i++) {
            int csock = clients[i].socket;
            short events = pollfds[i + 1].revents;
            if (csock == -1 || events == 0) {
                continue;
            }

            if (events & POLLNVAL) {
                disconnect_client(i);
                continue;
            }

            if (events & (POLLIN | POLLHUP | POLLERR)) {
                char request[BUFLEN];
                int received = recv_msg(csock, request);
                if (received <= 0) {
                    disconnect_client(i);
                    continue;
                }

                // set client username
                if (strncmp(request, "JOIN ", 5) == 0) {
                    char username[USERNAME_LEN];
                    if (clients[i].username[0] != '\0') {
                        send_msg(csock, "You have already joined the chat.");
                        continue;
                    }

                    if (sscanf(request + 5, "%31s", username) != 1) {
                        send_msg(csock, "Invalid username.");
                        continue;
                    }

                    snprintf(clients[i].username, sizeof(clients[i].username), "%s", username);
                    char reply[BUFLEN];
                    snprintf(reply, sizeof(reply), "Welcome to the chat, %s!", username);

                    if (send_msg(csock, reply) < 0) {
                        disconnect_client(i);
                        continue;
                    }
                    char notice[BUFLEN];
                    snprintf(notice, sizeof(notice), "%s joined the chat.", username);
                    printf("%s\n", notice);
                    log_message(notice);

                    // notify everyone except sender
                    broadcast_message(notice, csock);
                }

                else if (strncmp(request, "MSG ", 4) == 0) {
                    if (clients[i].username[0] == '\0') {
                        send_msg(csock, "Please join the chat first.");
                        continue;
                    }
                    char timestamp[16];
                    char message[BUFLEN];
                    get_timestamp(timestamp, sizeof(timestamp));
                    snprintf(message, sizeof(message), "[%s] %s: %.180s", timestamp, clients[i].username, request + 4);
                    printf("%s\n", message);
                    log_message(message);
                    broadcast_message(message, -1);
                }

                // quit command
                else if (strcmp(request, "QUIT") == 0) {
                    disconnect_client(i);
                }

                // improper user input
                else {
                    send_msg(csock, "Unknown request. Use a message or /quit.");
                }
            }
        }
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i].socket != -1) {
            close(clients[i].socket);
            clients[i].socket = -1;
        }
    }

    close(listen_sock);
    printf("Chat server shutting down.\n");
    return 0;
}

// TCP socket for server
static int server_init(void) {
    int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock < 0) {
        perror("socket call failed");
        return -1;
    }
    int yes = 1;
    setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    server_addr.sin_port = htons(SERVER_PORT);

    if (bind(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("bind failed");
        close(sock);
        return -1;
    }

    if (listen(sock, 10) < 0) {
        perror("listen failed");
        close(sock);
        return -1;
    }

    printf("Chat server listening on port %d\n", SERVER_PORT);
    return sock;
}

// new function to display available network ip's using getifaddrs()
static void show_network_addresses(void) {
    struct ifaddrs *interfaces;
    struct ifaddrs *ifa;

    char address[INET_ADDRSTRLEN];
    int found = 0;

    if (getifaddrs(&interfaces) < 0) {
        perror("getifaddrs failed");
        return;
    }

    printf("\nAvailable network addresses:\n");
    for (ifa = interfaces; ifa != NULL; ifa = ifa->ifa_next) {
        if (ifa->ifa_addr == NULL || !(ifa->ifa_flags & IFF_UP)) {
            continue;
        }
        // display ipv4
        if (ifa->ifa_addr->sa_family == AF_INET) {
            struct sockaddr_in *addr = (struct sockaddr_in *)ifa->ifa_addr;

            if (inet_ntop(AF_INET, &addr->sin_addr, address, sizeof(address)) != NULL) {
                printf("  %s: %s", ifa->ifa_name, address);

                if (ifa->ifa_flags & IFF_LOOPBACK) {
                    printf(" (loopback)");
                }

                printf("\n");
                found = 1;
            }
        }
    }

    if (!found) {
        printf("  No active IPv4 addresses found.\n");
    }

    printf("\nUse a non-loopback address to connect from another computer.\n\n");

    // free mem
    freeifaddrs(interfaces);
}

static int send_msg(int sock, const char *msg) {
    char buf[BUFLEN];
    memset(buf, 0, sizeof(buf));

    snprintf(buf, sizeof(buf), "%s", msg);

    size_t sent = 0;

    while (sent < BUFLEN) {
        ssize_t n = write(sock, buf + sent, BUFLEN - sent);

        if (n < 0 && errno == EINTR) {
            continue;
        }

        if (n <= 0) {
            return -1;
        }

        sent += (size_t)n;
    }

    return 0;
}


static int recv_msg(int sock, char *buf) {
    size_t got = 0;

    while (got < BUFLEN) {
        ssize_t n = read(sock, buf + got, BUFLEN - got);

        if (n < 0 && errno == EINTR) {
            continue;
        }

        if (n == 0) {
            return 0;
        }

        if (n < 0) {
            return -1;
        }

        got += (size_t)n;
    }

    buf[BUFLEN - 1] = '\0';
    return 1;
}

// Send a message to all connected clients except sender (except_socket)
static void broadcast_message(const char *message, int except_socket) {
    for (int i = 0; i < MAX_CLIENTS; i++) {
        int sock = clients[i].socket;

        if (sock != -1 && sock != except_socket) {
            if (send_msg(sock, message) < 0) {
                printf("Lost connection to client socket %d.\n", sock);
                close(sock);
                clients[i].socket = -1;
                clients[i].username[0] = '\0';
            }
        }
    }
}

// remove disconnected clients
static void disconnect_client(int index) {
    int sock = clients[index].socket;

    if (sock == -1) {
        return;
    }

    if (clients[index].username[0] != '\0') {
        char notice[BUFLEN];

        snprintf(notice, sizeof(notice), "%s left the chat.", clients[index].username);

        printf("%s\n", notice);
        log_message(notice);

        broadcast_message(notice, sock);
    }

    close(sock);

    clients[index].socket = -1;
    clients[index].username[0] = '\0';
}

// server chat log 
static void log_message(const char *message)
{
    FILE *fp = fopen(LOG_FILE, "a");

    if (fp == NULL) {
        perror("Could not open chat log");
        return;
    }

    char timestamp[32];
    time_t now = time(NULL);
    struct tm *time_info = localtime(&now);

    if (time_info != NULL) {
        strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", time_info);
    } else {
        snprintf(timestamp, sizeof(timestamp), "Unknown time");
    }

    fprintf(fp, "[%s] %s\n", timestamp, message);
    fclose(fp);
}

// get current time for messages
static void get_timestamp(char *out, size_t size) {
    time_t now = time(NULL);
    struct tm *time_info = localtime(&now);

    if (time_info != NULL) {
        strftime(out, size, "%H:%M:%S", time_info);
    } else {
        snprintf(out, size, "??:??:??");
    }
}
