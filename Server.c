/**
 * Joseph DeMarco
 *
 * TODO: describe server
 */

#include <errno.h> // TODO: remove?
#include <netdb.h> 
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h> 
#include <sys/socket.h>
#include <sys/types.h> 
#include <unistd.h>

#define MAX_MESSAGE_SIZE 256 // bytes
#define MAX_USERNAME_ROOM_STRING_SIZE 100
#define PORT "8000" // port that clients will connect to
// TODO: users, username size limit, chat text size limit

/**
 * Track current users, their usernames, and their current room
 */
struct user_info {
    int user_fd;
    char username[MAX_USERNAME_ROOM_STRING_SIZE];
    char room[MAX_USERNAME_ROOM_STRING_SIZE];
    int registered;
};

// TODO: create enum for existing rooms and array of names

/// globally accessible poll fds, user set, and server fd
struct pollfd *pfds = NULL;
int fd_count = 0;
int fd_size = 11;
struct user_info *users = NULL;
int user_size = 10;
int user_count = 0;
// file descriptor for server listening socket
int server;

/**
 * 
 * Function declarations
 * 
 */

/**
 * Return a listening socket.
 */
int set_up_server_socket();
/**
 * Process all existing client connections to handle messages and actions.
 */
void process_connections();
/**
 * Process new client connection, adding to set of fds.
 */
void handle_new_connection();
/**
 * Add a new user to the set of users and pfds by client fd. (Not for processing server info)
 */
void add_fd_to_pfds(int newfd);
/**
 * Process client data or client hangups.
 */
void handle_client_data(int *pfd_i);
/**
 * Remove a user from the set of users and pfds by client fd (Not for processing server info)
 */
void delete_disconnected_client_fd(int *i);
/**
 * TODO: Do i need pfdi here? need probably one of sender_fd or index
 */
void broadcast_to_room(int sender_fd, char *buf, size_t nbytes);
void process_client_command(int *pfd_i, int sender_fd, char* buf, size_t buf_size);
void set_username(int sender_fd, char *data);
/**
 * Get the index of user information for a given fd
 */
int find_fd_user_info_index(int sender_fd);
/**
 * Get the fd of the given username
 */
int find_fd_given_username(char *username);

/**
 * 
 * Main()
 * 
 */

/**
 * Set up chat server: socket, bind, listen, accept new connections
 */
int main() {
    // TODO: remove ipv6 references

    // create fds and user storage allocation
    pfds = malloc(sizeof *pfds * fd_size);
    users = malloc(sizeof *users * user_size);

    if (pfds == NULL || users == NULL) {
        perror("malloc");
        return 1;
    }

    // Socket, Bind, Listen
    server = set_up_server_socket();

    if (server == -1) {
        fprintf(stderr, "error getting server listening socket\n");
        exit(1);
    }

    // Add the listener fd to poll fds set
    // add new fd info to end of the array
    pfds[fd_count].fd = server;
    pfds[fd_count].events = POLLIN; // Check ready-to-read
    pfds[fd_count].revents = 0;

    fd_count++;

    puts("pollserver: waiting for connections...");

    // loop server activity
    while(1) {
        int poll_count = poll(pfds, fd_count, -1);

        if (poll_count == -1) {
            perror("poll");
            exit(1);
        }

        // Run through connections looking for data to read
        process_connections();
    }
    // TODO: add exit capability?

    // TODO: catch ctrl C so I can clean up fds and memory?
    // close all remaining fds from user array (excludes server)
    for(int i = 0; i < user_count; i++) {
        delete_disconnected_client_fd(&i);
        i--; // delete function copies last item over current, so re-evaluate current
    }
    close(server);
    free(users);
    free(pfds);
}

/**
 * 
 * Function definitions
 * 
 */

int set_up_server_socket()
{
    int server; // Listening socket file descriptor
    int yes=1; // For setsockopt() SO_REUSEADDR, below

    struct addrinfo query, *server_info, *p;

    // IPv4, TCP socket stream; build server info for socket command
    memset(&query, 0, sizeof query);
    query.ai_family = AF_INET;
    query.ai_socktype = SOCK_STREAM;
    query.ai_flags = AI_PASSIVE;
    // returns linked list
    int res;
    if ((res = getaddrinfo(NULL, PORT, &query, &server_info)) != 0) {
        fprintf(stderr, "pollserver: %s\n", gai_strerror(res));
        exit(1);
    }

    /// Get socket fd and bind
    // create server with information returned from getaddrinfo()
    for(p = server_info; p != NULL; p = p->ai_next) {
        server = socket(p->ai_family, p->ai_socktype, p->ai_protocol);
        if (server < 0) {
            continue;
        }

        // reuse addresses to avoid "address already in use"
        setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &yes,
                sizeof(int));

        if (bind(server, p->ai_addr, p->ai_addrlen) < 0) {
            close(server);
            continue;
        }
        break;
    }

    // If we got here, it means we didn't get bound
    if (p == NULL) {
        return -1;
    }

    freeaddrinfo(server_info);

    // Listen
    if (listen(server, 10) == -1) {
        return -1;
    }

    return server;
}

void process_connections() {
    for(int i = 0; i < fd_count; i++) {
        // Check for event
        if (pfds[i].revents & (POLLIN | POLLHUP)) {
            if (pfds[i].fd == server) { // server event
                handle_new_connection();
            } else { // client event
                // TODO: does the index need to be passed as a ref/pointer??? why??
                handle_client_data(&i);
            }
        }
    }
}

void handle_new_connection() {
    struct sockaddr_storage remoteaddr; // Client address
    socklen_t addrlen;

    addrlen = sizeof remoteaddr;
    // New client socket descriptor
    int newfd = accept(server, (struct sockaddr *)&remoteaddr, &addrlen);

    if (newfd == -1) {
        perror("accept");
    } else {
        add_fd_to_pfds(newfd);

        char username_req[MAX_MESSAGE_SIZE] = "Welcome to the chat server. Please input your username using the `/user <username>` command before you can send any messages.\n\0";
        send(newfd, username_req, strlen(username_req), 0);
        printf("pollserver: new connection from socket %d\n", newfd);
    }
}

void add_fd_to_pfds(int newfd) {
    // dynamic number of active connections, increase size if size limit reached
    if (fd_count == fd_size) {
        fd_size *= 2; // Double it
        pfds = realloc(pfds, sizeof(*pfds) * fd_size);
    }
    if (user_count == user_size) {
        user_size *= 2; // Double it
        users = realloc(users, sizeof(*users) * user_size);
    }

    // add new fd info to end of the array
    pfds[fd_count].fd = newfd;
    pfds[fd_count].events = POLLIN; // Check ready-to-read
    pfds[fd_count].revents = 0;

    // add user to end of users array
    users[user_count].user_fd = newfd;
    strncpy(users[user_count].username, "no_username_specified", sizeof(users[user_count].username));
    strncpy(users[user_count].room, "register_before_joining_a_room", sizeof(users[user_count].room));
    users[user_count].registered = 0;

    fd_count++;
    user_count++;
}

void handle_client_data(int *pfd_i) {
    char buf[MAX_MESSAGE_SIZE + 1]; // Buffer for client data + 1 for null termination

    int nbytes = recv(pfds[*pfd_i].fd, buf, sizeof buf, 0);

    if (nbytes > 0) { // add null terminator for string handling
        buf[nbytes] = '\0';
    }

    int sender_fd = pfds[*pfd_i].fd;

    // Got error or connection closed by client
    if (nbytes <= 0) {
        if (nbytes == 0) {
            // Connection closed
            printf("pollserver: socket %d hung up\n", sender_fd);
        } else {
            perror("recv");
        }

        // broadcast disconnect message
        int user_index = find_fd_user_info_index(sender_fd);
        snprintf(buf, sizeof(buf), "%s has disconnected", users[user_index].username);
        for(int j = 0; j < user_count; j++) {
            int dest_fd = users[j].user_fd;
            // TODO: filter fds by room, PM
            // don't send to server or the origin of message
            if (dest_fd != server && dest_fd != sender_fd) {
                if (send(dest_fd, buf, strlen(buf), 0) == -1) {
                    perror("send");
                }
            }
        }
        delete_disconnected_client_fd(pfd_i);

        // reexamine the index that had the last entry copied onto it
        (*pfd_i)--;

    } else { // data received from client
        if (buf[0] == '/') { // command indicator
            process_client_command(pfd_i, sender_fd, buf, strlen(buf));
        } else { // message to room
            broadcast_to_room(sender_fd, buf, strlen(buf));
        }
    }
}

void delete_disconnected_client_fd(int *i) {
    int user_index = find_fd_user_info_index(pfds[*i].fd);
    if(user_index == -1) { // could be server
        fprintf(stderr, "No user information found with fd %i from users: could not find user index. Skipping user deletion.", pfds[*i].fd);
        return;
    }

    // Copy the one from the end over this one and decrease fd count
    close(pfds[*i].fd);
    if (*i != fd_count - 1)
        pfds[*i] = pfds[fd_count-1];
    fd_count--;

    // rm from users
    if (user_index != user_count - 1)
        users[user_index] = users[user_count - 1];
    user_count--;
}

void broadcast_to_room(int sender_fd, char *buf, size_t nbytes) {
    // TODO: remove this log?
    printf("pollserver: recv from fd %d: %ld bytes, %s", sender_fd, nbytes, buf);
    // TODO: update to send to specific set of fds or specific fd
    // TODO: messages for leaving/joining room?
    int user_index = find_fd_user_info_index(sender_fd);
    if(user_index == -1) {
        fprintf(stderr, "Failed to find user index with fd %d. Skipping message.", sender_fd);
        return;
    }
    if (!users[user_index].registered) { // user not registered, cannot send message yet
        char not_registered[MAX_MESSAGE_SIZE] = "SERVER_ERR: You must register with a username (`/user <username>`) before sending a message\n\0";
        send(sender_fd, not_registered, strlen(not_registered), 0);
        return;
    }
    for(int j = 0; j < user_count; j++) {
        if (!users[j].registered) continue; // user must be registered to receive messages
        if (strcmp(users[j].room, users[user_index].room) == 0) { // same room only for standard message
            int dest_fd = users[j].user_fd;
            // don't send to server or the origin of message
            if (dest_fd != server && dest_fd != sender_fd) {
                // TODO: append username before sending out again
                // TODO: append [room] or [private], print back to buffer with formatting...?
                if (send(dest_fd, buf, nbytes, 0) == -1) {
                    perror("send");
                }
            }
        }
    }
}
// TODO: think about what pfd_i actually is an if it needs to be sent as a pointer or just as the index of the sender...?
void process_client_command(int *pfd_i,  int sender_fd, char* buf, size_t buf_size) {

    char *command = strtok(buf, " "); // take the first "token" of the buffer as the command
    char *data = strtok(NULL, "\n"); // get rest of input as one string
    // TODO: check for missing data
    // TODO: how to get new 'data' buf size...
    // strlen + 1 gets length of the newly referenced string plus 1 for \0
    if (strcmp(command, "/user") == 0) {
        set_username(sender_fd, data);
        return;
    } else if (strcmp(command, "/join") == 0) {
        // change current fd associated room
    } else if (strcmp(command, "/msg") == 0) {
        // send PM
    } else { // others? help?
        char invalid_command[MAX_MESSAGE_SIZE];
        snprintf(invalid_command, MAX_MESSAGE_SIZE, "Invalid command: %s.\n", command);
        send(sender_fd, invalid_command, strlen(invalid_command), 0);
    }
}

void set_username(int sender_fd, char *data) {
    if (find_fd_given_username(data) != -1) { // existing fd found with username
        char username_uniq[MAX_MESSAGE_SIZE];
        snprintf(username_uniq, sizeof(username_uniq), "Usename %s already in use. Please try again for a unique username\n", data);
        send(sender_fd, username_uniq, strlen(username_uniq), 0);
        return;
    }
    // Username unique: no existing fd with given username found
    int user_index = find_fd_user_info_index(sender_fd);
    if (user_index == -1) {
        char username_uniq[MAX_MESSAGE_SIZE] = "Failed to set username. Could not find associated user info\n\0";
        fprintf(stderr, "Failed to set username for %i fd client", sender_fd);
        send(sender_fd, username_uniq, strlen(username_uniq), 0);
        return;
    }
    if (strlen(data) >= MAX_USERNAME_ROOM_STRING_SIZE) {
        char username_uniq[MAX_MESSAGE_SIZE] = "Input username is too long. Please try again.\n\0";
        fprintf(stderr, "Failed to set username for %i fd client: username too long", sender_fd);
        send(sender_fd, username_uniq, strlen(username_uniq), 0);
        return;
    }
    // set valid username, registered, and default room
    strncpy(users[user_index].username, data, sizeof(users[user_index].username));
    users[user_index].registered = 1;
    strncpy(users[user_index].room, "General", sizeof(users[user_count].room));
    char username_uniq[MAX_MESSAGE_SIZE];
    snprintf(username_uniq, MAX_MESSAGE_SIZE, "Username successfully set, welcome to the '%s' chat. You have been granted chatting privileges.\n", users[user_index].room);
    send(sender_fd, username_uniq, strlen(username_uniq), 0);

    // broadcast successful user registration/joining of General room
    char user_joined[MAX_MESSAGE_SIZE];
    // TODO: This broadcast sends, but only comes after i send something new?
    /**
     * why don't i receive registration messages?
/user new registration
client: received tryagain joined Generalclient: received Username successfully set, welcome to the 'General' chat. You have been granted chatting privileges.
     */
    snprintf(user_joined, sizeof(user_joined), "%s joined %s\n", users[user_index].username, users[user_index].room);
    broadcast_to_room(sender_fd, user_joined, strlen(user_joined));
}

// TODO: check return -1s are checked for these finders
int find_fd_user_info_index(int sender_fd) {
    // loop through array of users to find the current user's index 
    for(int i = 0; i < user_count; i++) {
        if (users[i].user_fd == sender_fd) return i;
    }
    return -1;
}

int find_fd_given_username(char *username) {
    // loop through array of users to find the username's fd
    for(int i = 0; i < user_count; i++) {
        if (strcmp(users[i].username, username) == 0) return users[i].user_fd;
    }
    return -1;
}
