
/**********************************************
* @file: ChatClient.c
* @author: Joey Hernandez
* @date: 12/11/26
* @brief: TCP chat client for Lab 15 Final
*
* compile: make file
*
***********************************************/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <poll.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>

#define SERVER_PORT 4321
#define BUFLEN 256
#define USERNAME_LEN 32

static int client_init(const char *server_ip);
static int send_msg(int sock, const char *msg);
static int recv_msg(int sock, char *buf);
static int read_username(char *username, size_t size);


int main(int argc, char *argv[]) {
    // server ip is entered when running the client
    if (argc != 2) {
        printf("Usage: %s <server-ip>\n", argv[0]);
        printf("Example: %s 192.168.1.25\n", argv[0]);
        return 1;
    }

    // prevent client from closing unexpectedly
    signal(SIGPIPE, SIG_IGN);

    int sock = client_init(argv[1]);

    if (sock < 0) {
        return 1;
    }

    char username[USERNAME_LEN];

    if (!read_username(username, sizeof(username))) {
        close(sock);
        return 0;
    }

    // send username to server
    char request[BUFLEN];
    snprintf(request, sizeof(request), "JOIN %s", username);

    if (send_msg(sock, request) < 0) {
        printf("Could not send username to server.\n");
        close(sock);
        return 1;
    }

    printf("\nConnected to chat server as %s!\n", username);
    printf("Type /help for available commands.\n\n");

    char line[BUFLEN - 4];
    char reply[BUFLEN];
    int running = 1;

    // client main loop
    while (running) {
        struct pollfd pollfds[2];

        // check server for incoming messages
        pollfds[0].fd = sock;
        pollfds[0].events = POLLIN;
        pollfds[0].revents = 0;

        // check keyboard for user input
        pollfds[1].fd = STDIN_FILENO;
        pollfds[1].events = POLLIN;
        pollfds[1].revents = 0;

        int activity = poll(pollfds, 2, -1);

        if (activity < 0) {
            if (errno == EINTR) {
                continue;
            }

            perror("poll failed");
            break;
        }

        if (pollfds[0].revents & (POLLIN | POLLHUP | POLLERR)) {
            int received = recv_msg(sock, reply);

            if (received <= 0) {
                printf("\nServer disconnected.\n");
                break;
            }

            printf("%s\n", reply);
            fflush(stdout);
        }

        if (running && (pollfds[1].revents & (POLLIN | POLLHUP))) {
            if (fgets(line, sizeof(line), stdin) == NULL) {
                send_msg(sock, "QUIT");
                break;
            }

            if (strchr(line, '\n') == NULL && !feof(stdin)) {
                int ch;

                // remove extra characters if too long
                while ((ch = getchar()) != '\n' && ch != EOF) {}
                printf("Message was too long and was shortened.\n");
            }

            line[strcspn(line, "\r\n")] = '\0';

            if (line[0] == '\0') {
                continue;
            }

            // help command
            if (strcmp(line, "/help") == 0) {
                printf("\nAvailable commands:\n");
                printf("  /help  - Display available commands\n");
                printf("  /quit  - Leave the chat\n\n");
            }

            // quit command
            else if (strcmp(line, "/quit") == 0) {
                send_msg(sock, "QUIT");
                running = 0;
            }

            else {
                snprintf(request, sizeof(request), "MSG %s", line);

                if (send_msg(sock, request) < 0) {
                    printf("Lost connection to the server.\n");
                    running = 0;
                }
            }
        }
    }

    close(sock);

    printf("Disconnected from chat.\n");
    return 0;
}


// TCP socket to connect to server
static int client_init(const char *server_ip) {
    int sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (sock < 0) {
        perror("socket call failed");
        return -1;
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);

    if (inet_pton(AF_INET, server_ip, &server_addr.sin_addr) != 1) {
        printf("Invalid server IP address: %s\n", server_ip);
        close(sock);
        return -1;
    }

    if (connect(sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        perror("Could not connect to server");
        close(sock);
        return -1;
    }

    return sock;
}


// function to set username
static int read_username(char *username, size_t size) {
    char line[BUFLEN];

    while (1) {
        printf("Enter username (1-%zu characters, no spaces): ", size - 1);
        fflush(stdout);

        if (fgets(line, sizeof(line), stdin) == NULL) {
            return 0;
        }

        line[strcspn(line, "\r\n")] = '\0';

        if (line[0] == '\0') {
            printf("Username cannot be empty.\n");
        }
        else if (strlen(line) >= size) {
            printf("Username is too long.\n");
        }
        else if (strpbrk(line, " \t") != NULL) {
            printf("Username cannot contain spaces.\n");
        }
        else {
            snprintf(username, size, "%s", line);
            return 1;
        }
    }
}

// function to send message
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


// function to receive message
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
