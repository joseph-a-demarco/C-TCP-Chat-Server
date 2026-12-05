/**
 * Joseph DeMarco
 *
 * Unix & C Programming
 * Final Project: TCP Chat Server and Clients
 * 
 * Server definition: handles chat organization, client handling, message handling, chat rooms and private messages
 * file descriptor management and polling
 */

#include <netdb.h> 
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h> 
#include <sys/socket.h>
#include <sys/types.h> 
#include <unistd.h>

#define MAX_MESSAGE_SIZE 1024 // bytes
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

const char *rooms[] = { "General", "Engineering", "Software Developers", "Support", "Random" };
int num_rooms = 5; // sizeof(rooms) / sizeof(rooms[0]);

char help_message[MAX_MESSAGE_SIZE] =
    "\n========== CHAT SERVER HELP ==========\n"
    "USER REGISTRATION:\n"
    "  /user <username>              Set your username and join General.\n"
    "\n"
    "CHAT COMMANDS:\n"
    "  /join <room name>             Join or switch to a chat room.\n"
    "  /msg <username>: <message>     Send a private message to a user.\n"
    "  <message>                     Send a message to everyone in your room.\n"
    "\n"
    "INFORMATION COMMANDS:\n"
    "  /rooms                        List all available chat rooms.\n"
    "  /users                        List all connected, registered users.\n"
    "  /users_in_my_room             List users currently in your room.\n"
    "  /help                         Display this help message.\n"
    "\n"
    "AVAILABLE ROOMS:\n"
    "  General | Engineering | Software Developers | Support | Random\n"
    "\n"
    "NOTES:\n"
    "  - You must register with /user before using chat commands.\n"
    "  - Room messages are only delivered to users in the same room.\n"
    "  - Private messages are delivered only to the specified recipient.\n"
    "  - Room names containing spaces must be entered exactly as shown.\n"
    "=====================================\n";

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
int add_fd_to_pfds(int newfd);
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
void broadcast_to_senders_room(int sender_fd, char *buf, size_t nbytes);
void send_private_message_to_username(int sender_fd, char *recipient_username, char *msg);
void process_client_command(int sender_fd, char* buf);
void set_username(int sender_fd, char *data);
/**
 * Get the index of user information for a given fd
 */
int find_fd_user_info_index(int sender_fd);
/**
 * Get the fd of the given username
 */
int find_fd_given_username(char *username);
void change_room(int sender_fd, char *new_room);
void print_available_rooms(int sender_fd);
void print_connected_user_usernames(int sender_fd);
void print_user_in_current_user_room(int sender_fd);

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
    // TODO: partial sends?
    // TODO: errors to stderr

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

    freeaddrinfo(server_info); // free before any returns

    // If we got here, it means we didn't get bound
    if (p == NULL) {
        // don't need to free server bc it is already closed if bind fails
        return -1;
    }

    // Listen
    if (listen(server, 10) == -1) {
        close(server);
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
        if (add_fd_to_pfds(newfd) == -1) {
            fprintf(stderr, "ERROR: Failed to add new user. Memory realloc failed.");
            char realloc_fail[MAX_MESSAGE_SIZE] = "SERVER_ERR: Maximum users reached, memory expansion failed. Please try again or wait for an open user spot.\n";
            if (send(newfd, realloc_fail, strlen(realloc_fail), MSG_NOSIGNAL) == -1) {
                perror("send");
            }
            close(newfd);
        }
        char username_req[MAX_MESSAGE_SIZE] = "Welcome to the chat server. Please input your username using the `/user <username>` command before you can send any messages.\n";
        if (send(newfd, username_req, strlen(username_req), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        printf("pollserver: new connection from socket %d\n", newfd);
    }
}

int add_fd_to_pfds(int newfd) {
    // dynamic number of active connections, increase size if size limit reached
    if (fd_count == fd_size) {
        struct pollfd *temp = realloc(pfds, sizeof(*pfds) * fd_size*2);
        if (temp == NULL) {
            perror("realloc");
            return -1; // Or propagate an error to the caller
        }
        pfds = temp;
        fd_size *= 2;
    }

    if (user_count == user_size) {
        struct user_info *temp = realloc(users, sizeof(*users) * user_size*2);
        if (temp == NULL) {
            perror("realloc");
            return -1; // Or propagate an error to the caller
        }
        users = temp;
        user_size *= 2;
    }

    // add new fd info to end of the array
    pfds[fd_count].fd = newfd;
    pfds[fd_count].events = POLLIN; // Check ready-to-read
    pfds[fd_count].revents = 0;

    // add user to end of users array
    users[user_count].user_fd = newfd;
    strncpy(users[user_count].username, "no_username_specified", sizeof(users[user_count].username));
    users[user_count].username[sizeof(users[user_count].username) - 1] = '\0';
    strncpy(users[user_count].room, "register_before_joining_a_room", sizeof(users[user_count].room));
    users[user_count].room[sizeof(users[user_count].room) - 1] = '\0';
    users[user_count].registered = 0;

    fd_count++;
    user_count++;

    return 0;
}

void handle_client_data(int *pfd_i) {
    // handle size 1024 as one message, overflow becomes a second message
    char buf[MAX_MESSAGE_SIZE + 2]; // Buffer for client data + 2 for null termination and ensuring newline on overflow message

    int nbytes = recv(pfds[*pfd_i].fd, buf, sizeof(buf) -2, 0); // save two chars for \n\0

    // if a message is larger than the limit, add a newline and process the overflow as a new message
    if (nbytes > 0) {
        if (buf[nbytes-1] != '\n') { // if message is at overflow and doesn't already have a newline, add one, and add terminator
            buf[nbytes] = '\n';
            buf[nbytes+1] = '\0';
        } else { // newline already present at end of message, add terminator
            buf[nbytes] = '\0';
        }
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
        if (user_index == -1) {
            printf("pollserver: fd %d has no user info while disconnecting. Skip disconnect broadcast\n", sender_fd);
        }
        // Send disconnect to all, regardless of room, so users know a user cannot receive PMs anymore
        if (user_index != -1 && users[user_index].registered) { // only broadcast disconnect if user had been registered 
            snprintf(buf, sizeof(buf), "USER DISCONNECT: %s has disconnected.\n", users[user_index].username);
            for(int j = 0; j < user_count; j++) {
                int dest_fd = users[j].user_fd;
                // don't send to server or the origin of message
                if (dest_fd != server && dest_fd != sender_fd) {
                    if (send(dest_fd, buf, strlen(buf), MSG_NOSIGNAL) == -1) {
                        perror("send");
                    }
                }
            }
        }
        delete_disconnected_client_fd(pfd_i);

        // reexamine the index that had the last entry copied onto it
        (*pfd_i)--;

    } else { // data received from client
        if (buf[0] == '/') { // command indicator
            process_client_command(sender_fd, buf);
        } else { // message to room
            broadcast_to_senders_room(sender_fd, buf, strlen(buf));
        }
    }
}

void delete_disconnected_client_fd(int *i) {
    int fd_to_delete = pfds[*i].fd;
    int user_index = find_fd_user_info_index(fd_to_delete);
    // Copy the one from the end over this one and decrease fd count
    close(pfds[*i].fd);
    if (*i != fd_count - 1)
        pfds[*i] = pfds[fd_count-1];
    fd_count--;

    if(user_index == -1) { // could be server
        fprintf(stderr, "delete_disconnected_client_fd: No user information found with fd %i from users. Fd closed.\n", fd_to_delete);
        return;
    }

    // rm from users
    if (user_index != user_count - 1)
        users[user_index] = users[user_count - 1];
    user_count--;
}

void broadcast_to_senders_room(int sender_fd, char *buf, size_t nbytes) {
    // TODO: remove this log?
    printf("pollserver: recv from fd %d: %zu bytes, %s", sender_fd, nbytes, buf);
    int user_index = find_fd_user_info_index(sender_fd);
    if(user_index == -1) {
        fprintf(stderr, "Failed to find user index with fd %d. Skipping message.\n", sender_fd);
        return;
    }
    if (!users[user_index].registered) { // user not registered, cannot send message yet
        char not_registered[MAX_MESSAGE_SIZE] = "SERVER_ERR: You must register with a username (`/user <username>`) before sending a message\n";
        if (send(sender_fd, not_registered, strlen(not_registered), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }
    // message with room and user prepended
    char rm_user_msg[MAX_MESSAGE_SIZE + 2*MAX_USERNAME_ROOM_STRING_SIZE + 10];
    snprintf(rm_user_msg, sizeof(rm_user_msg), "[%s] %s: %s", users[user_index].room, users[user_index].username, buf); // 
    for(int j = 0; j < user_count; j++) {
        if (!users[j].registered) continue; // user must be registered to receive messages
        if (strcmp(users[j].room, users[user_index].room) == 0) { // same room only for standard message
            int dest_fd = users[j].user_fd;
            // don't send to server or the origin of message
            if (dest_fd != server && dest_fd != sender_fd) {
                if (send(dest_fd, rm_user_msg, strlen(rm_user_msg), MSG_NOSIGNAL) == -1) {
                    perror("send");
                }
            }
        }
    }
}

void send_private_message_to_username(int sender_fd, char *recipient_username, char *msg) {
    if (recipient_username == NULL || msg == NULL) {
        char pm_resp[MAX_MESSAGE_SIZE] = "SERVER_ERR: Failed to send private message: No recipient username and message specified.\n";
        if (send(sender_fd, pm_resp, strlen(pm_resp), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }
    int recipient_fd = find_fd_given_username(recipient_username);
    if (recipient_fd == -1) {
        char pm_resp[MAX_MESSAGE_SIZE];
        snprintf(pm_resp, sizeof(pm_resp), "Failed to send private message: No user with name '%s' is connected to the server. Use '/users' to see the list of connected users.\n", recipient_username);
        if (send(sender_fd, pm_resp, strlen(pm_resp), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }
    int user_index = find_fd_user_info_index(sender_fd);
    if (user_index == -1) {
        char username_uniq[MAX_MESSAGE_SIZE] = "Failed to send private message. Could not find your associated user info.\n";
        fprintf(stderr, "Failed to send private message for %i fd client to %s\n", sender_fd, recipient_username);
        if (send(sender_fd, username_uniq, strlen(username_uniq), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }
    // TODO: append [private]
    char priv_msg[MAX_MESSAGE_SIZE + 2*MAX_USERNAME_ROOM_STRING_SIZE + 10];
    snprintf(priv_msg, sizeof(priv_msg), "[PRIVATE] %s: %s\n", users[user_index].username, msg); // 
    if (send(recipient_fd, priv_msg, strlen(priv_msg), MSG_NOSIGNAL) == -1) {
        perror("send");
    }
}

void process_client_command(int sender_fd, char* buf) {

    char *command = strtok(buf, " \r\n"); // take the first "token" of the buffer as the command, catch space or newline for commands without args

    if (command == NULL) return;

    int user_index = find_fd_user_info_index(sender_fd);
    if (user_index == -1) {
        char find_user_permissions[MAX_MESSAGE_SIZE];
        snprintf(find_user_permissions, sizeof(find_user_permissions), "SERVER_ERR: Could not find user info for fd: %i. Skipping command.\n", sender_fd);
        fprintf(stderr, "Could not find user info for fd: %i. Skipping command.\n", sender_fd);
        if (send(sender_fd, find_user_permissions, strlen(find_user_permissions), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }

    if (strcmp(command, "/user") == 0) {
        char *data = strtok(NULL, "\n"); // get rest of input as one string
        set_username(sender_fd, data);
    // user must be registered for commands other than /users and /help
    } else if (strcmp(command, "/join") == 0 && users[user_index].registered) {
        char *data = strtok(NULL, "\n"); // get rest of input as one string
        change_room(sender_fd, data);
    } else if (strcmp(command, "/msg") == 0 && users[user_index].registered) {
        // private message requires different input tokenization: username of recipient, message
        char *recipient_username = strtok(NULL, ":"); // get rest of input as one string
        char *msg = strtok(NULL, "\r\n"); // get rest of input as one string
        send_private_message_to_username(sender_fd, recipient_username, msg);
    } else if (strcmp(command, "/rooms") == 0 && users[user_index].registered) {
        print_available_rooms(sender_fd);
    } else if (strcmp(command, "/users") == 0 && users[user_index].registered) {
        // list connected users
        print_connected_user_usernames(sender_fd);
    } else if (strcmp(command, "/users_in_my_room") == 0 && users[user_index].registered) {
        // list users in my room
        print_user_in_current_user_room(sender_fd);
    } else if (strcmp(command, "/help") == 0) {
        // list commands
        if (send(sender_fd, help_message, strlen(help_message), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
    } else { // others? help?
        char invalid_command[MAX_MESSAGE_SIZE];
        snprintf(invalid_command, MAX_MESSAGE_SIZE, "INPUT_ERR: Invalid or Unauthorized command: '%s'.\n\
    Leading character '/' reserved for command input.\n\
    Ensure you are registered with a username set using `/user`.\n", command);
        if (send(sender_fd, invalid_command, strlen(invalid_command), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
    }
}

void set_username(int sender_fd, char *data) {
    if (data == NULL) {
        char missing_data[MAX_MESSAGE_SIZE] = "INPUT_ERR: `/user` command input missing username\n";
        if (send(sender_fd, missing_data, strlen(missing_data), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }
    if (find_fd_given_username(data) != -1) { // existing fd found with username
        char username_uniq[MAX_MESSAGE_SIZE];
        snprintf(username_uniq, sizeof(username_uniq), "Username %s already in use. Please try again for a unique username\n", data);
        if (send(sender_fd, username_uniq, strlen(username_uniq), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }
    // Username unique: no existing fd with given username found
    int user_index = find_fd_user_info_index(sender_fd);
    if (user_index == -1) {
        char username_uniq[MAX_MESSAGE_SIZE] = "Failed to set username. Could not find associated user info\n";
        fprintf(stderr, "Failed to set username for %i fd clien\nt", sender_fd);
        if (send(sender_fd, username_uniq, strlen(username_uniq), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }
    if (strlen(data) >= MAX_USERNAME_ROOM_STRING_SIZE) {
        char username_uniq[MAX_MESSAGE_SIZE] = "Input username is too long. Please try again.\n";
        fprintf(stderr, "Failed to set username for %i fd client: username too long\n", sender_fd);
        if (send(sender_fd, username_uniq, strlen(username_uniq), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }
    // set valid username, registered, and default room
    // TODO: ensure null terminator on all strncpy?
    strncpy(users[user_index].username, data, sizeof(users[user_index].username)-1);
    users[user_index].username[sizeof(users[user_index].username) - 1] = '\0'; // null terminate end of new string just in case
    users[user_index].registered = 1;
    strncpy(users[user_index].room, "General\0", sizeof(users[user_index].room));
    char username_uniq[MAX_MESSAGE_SIZE];
    snprintf(username_uniq, MAX_MESSAGE_SIZE, "Username successfully set, welcome to the '%s' chat. You have been granted chatting privileges.\n", users[user_index].room);
    if (send(sender_fd, username_uniq, strlen(username_uniq), MSG_NOSIGNAL) == -1) {
        perror("send");
    }

    // broadcast successful user registration/joining of General room
    char user_joined[MAX_MESSAGE_SIZE];
    snprintf(user_joined, sizeof(user_joined),"**%s joined %s**\n", users[user_index].username, users[user_index].room);
    broadcast_to_senders_room(sender_fd, user_joined, strlen(user_joined));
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
        if (users[i].registered && strcmp(users[i].username, username) == 0) return users[i].user_fd;
    }
    return -1;
}

void change_room(int sender_fd, char *new_room) {
    // change current fd associated room
    if (new_room == NULL) {
        char missing_data[MAX_MESSAGE_SIZE] = "INPUT_ERR: `/join` command input missing room name. Use `/rooms` to list available rooms\n";
        if (send(sender_fd, missing_data, strlen(missing_data), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }
    // ensure room exists
    int valid_room = 0;
    for (int i = 0; i < num_rooms; i++) {
        if (strcmp(new_room, rooms[i]) == 0) valid_room = 1;
    }
    if (!valid_room) { // room does not exist
        char set_room_resp[MAX_MESSAGE_SIZE];
        snprintf(set_room_resp, sizeof(set_room_resp), "Failed to change room. Could not find room: %s. Use `/rooms` to list available rooms.\n", new_room);
        if (send(sender_fd, set_room_resp, strlen(set_room_resp), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }
    int user_index = find_fd_user_info_index(sender_fd);
    if (user_index == -1) {
        char set_room_resp[MAX_MESSAGE_SIZE] = "Failed to change room. Could not find associated user info\n";
        fprintf(stderr, "Failed to set username for %i fd client\n", sender_fd);
        if (send(sender_fd, set_room_resp, strlen(set_room_resp), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
        return;
    }

    if (strcmp(users[user_index].room, new_room) == 0) return; // already in requested room, no-op

    // broadcast leave message to old user room before changing
    // NOTE: technically, if strncpy fails to update room, the leave notification would not be accurate, but willing to take that risk for a simple project
    char user_left[MAX_MESSAGE_SIZE];
    snprintf(user_left, sizeof(user_left), "**%s has left %s**\n", users[user_index].username, users[user_index].room);
    broadcast_to_senders_room(sender_fd, user_left, strlen(user_left));

    // set user room to new room
    strncpy(users[user_index].room, new_room, sizeof(users[user_index].room)-1);
    users[user_index].room[sizeof(users[user_index].room) - 1] = '\0'; // null terminate end of new string just in case

    // broadcast join message
    char user_joined[MAX_MESSAGE_SIZE];
    snprintf(user_joined, sizeof(user_joined), "**%s joined %s**\n", users[user_index].username, users[user_index].room);
    broadcast_to_senders_room(sender_fd, user_joined, strlen(user_joined));
}

void print_available_rooms(int sender_fd) {
    // loop through rooms and send each name
    char room_list_prefix[MAX_MESSAGE_SIZE] = "Available rooms:\n";
    if (send(sender_fd, room_list_prefix, strlen(room_list_prefix), MSG_NOSIGNAL) == -1) {
        perror("send");
    }
    for(int i = 0; i < num_rooms; i++) {
        char room[MAX_MESSAGE_SIZE];
        snprintf(room, sizeof(room), "     %s\n", rooms[i]);
        if (send(sender_fd, room, strlen(room), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
    }
}

void print_connected_user_usernames(int sender_fd) {
    // loop through array of users and send list
    char connected_users_prefix[MAX_MESSAGE_SIZE] = "Connected Users:\n";
    if (send(sender_fd, connected_users_prefix, strlen(connected_users_prefix), MSG_NOSIGNAL) == -1) {
        perror("send");
    }
    for(int i = 0; i < user_count; i++) {
        if (!users[i].registered) continue; // only registered users
        char connected_user[MAX_MESSAGE_SIZE];
        snprintf(connected_user, sizeof(connected_user), "     %s\n", users[i].username);
        if (send(sender_fd, connected_user, strlen(connected_user), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
    }
}

void print_user_in_current_user_room(int sender_fd) {
    // loop through array of users to send list of users in current user's room
    int user_index = find_fd_user_info_index(sender_fd);
    if(user_index == -1) {
        fprintf(stderr, "Failed to find user index with fd %d. Skipping message.\n", sender_fd);
        return;
    }
    char connected_users_prefix[MAX_MESSAGE_SIZE];
    snprintf(connected_users_prefix, sizeof(connected_users_prefix), "Users in %s\n", users[user_index].room);
    if (send(sender_fd, connected_users_prefix, strlen(connected_users_prefix), MSG_NOSIGNAL) == -1) {
        perror("send");
    }
    for(int i = 0; i < user_count; i++) {
        if (!users[i].registered) continue; // only registered users

        // if not in current user's room, skip
        if (strcmp(users[i].room, users[user_index].room) != 0) continue;
        char connected_user[MAX_MESSAGE_SIZE];
        snprintf(connected_user, sizeof(connected_user), "     %s\n", users[i].username);
        if (send(sender_fd, connected_user, strlen(connected_user), MSG_NOSIGNAL) == -1) {
            perror("send");
        }
    }
}