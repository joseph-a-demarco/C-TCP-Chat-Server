/**
 * Joseph DeMarco
 * 
 * TODO: describe client
 */

#include <arpa/inet.h> // inet_addr()
#include <netdb.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <unistd.h>

#define MAX_MESSAGE_SIZE 256 // bytes
#define PORT "8000"
#define STDIN_INDEX 0
#define SOCKET_INDEX 1

/**
 * Get socket and connect
 */
int connect_to_server();
// TODO: doc comments
void handle_client(int socket_fd, struct pollfd *pfds);
void handle_client_user_input(int socket_fd);

int main()
{
    // create fds storage allocation
    struct pollfd *pfds = malloc(sizeof *pfds * 2); // track 2 fds, stdin and server

    // Add STDIN to client polling
    pfds[STDIN_INDEX].fd = STDIN_FILENO;
    pfds[STDIN_INDEX].events = POLLIN;
    pfds[STDIN_INDEX].revents = 0;

    int socket_fd = connect_to_server();
    // TODO: handle connect_to_server() failures??
    // Add socket fd to polling
    pfds[SOCKET_INDEX].fd = socket_fd;
    pfds[SOCKET_INDEX].events = POLLIN;
    pfds[SOCKET_INDEX].revents = 0;

    while(1) {
        int poll_count = poll(pfds, 2, -1);

        if (poll_count == -1) {
            perror("poll");
            exit(1);
        }

        // function for chat
        handle_client(socket_fd, pfds);
    }
    // close the socket
    close(socket_fd);
    free(pfds);
}

int connect_to_server() {

    int socket_fd;
    struct addrinfo query, *server_info, *p;

    memset(&query, 0, sizeof query);
    query.ai_family = AF_INET;
    query.ai_socktype = SOCK_STREAM;

    // TODO: detemine if NULL or a hostname??
    int res;
    if ((res = getaddrinfo("127.0.0.1", PORT, &query, &server_info)) != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(res));
        exit(1);
    }

    // loop through all the results and connect to the first we can
    for(p = server_info; p != NULL; p = p->ai_next) {

        // socket create and verification
        socket_fd = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (socket_fd == -1) {
            perror("client: socket failed");
            exit(1);
        }
        // TODO: set an IP?? servaddr.sin_addr.s_addr = inet_addr("127.0.0.1");

        // connect the client socket to server socket
        if (connect(socket_fd, p->ai_addr, p->ai_addrlen) != 0) {
            perror("client: connect failed");
            close(socket_fd);
            continue;
        }

        printf("connected to the server..\n");
        break;
    }

    if (p == NULL) {
        fprintf(stderr, "client: failed to connect\n");
        exit(2);
    }

    freeaddrinfo(server_info); // all done with this structure
    return socket_fd;
}

void handle_client(int socket_fd, struct pollfd *pfds)
{
    // Check for event
    if (pfds[STDIN_INDEX].revents & (POLLIN | POLLHUP)) {
        // handle std in event
        handle_client_user_input(socket_fd);
    }
    if (pfds[SOCKET_INDEX].revents & (POLLIN | POLLHUP)) {
        // received on socket
        int numbytes = 0;
        char buf[MAX_MESSAGE_SIZE];
        if ((numbytes = recv(socket_fd, buf, MAX_MESSAGE_SIZE-1, 0)) == -1) {
            perror("client: recv");
            exit(1);
        } else if (numbytes == 0) {
            // TODO: handle server disconnect
            printf("Server disconnect: exiting");
            exit(0);
        }
        buf[numbytes] = '\0';

        printf("client: received %s",buf);
    }
    // if ((*pfds)[SOCKET_INDEX].revents & POLLOUT) {
    //     // handle socket output event
    // }
    // char buff[MAX_MESSAGE_SIZE];
    // int n;
    // for (;;) {
    //     bzero(buff, sizeof(buff));
    //     read(socket_fd, buff, sizeof(buff));
    //     printf("From Server : %s", buff);
    //     if ((strncmp(buff, "exit", 4)) == 0) {
    //         printf("Client Exit...\n");
    //         break;
    //     }
    // }
}

void handle_client_user_input(int socket_fd) {
    char input[MAX_MESSAGE_SIZE];
    if (fgets(input, sizeof(input), stdin) == NULL) {
        // exit if "end of input"
        if (feof(stdin)) {
            exit(3);
        }
        perror("client: fgets");
        return;
    }
    send(socket_fd, input, strlen(input), 0);
    // TODO: parse input for specific commands:
    /**
     * exit
     * /room room name
     * /PM username
     * /disconnect
     */
}

