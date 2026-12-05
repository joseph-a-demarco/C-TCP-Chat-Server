# TCP Chat Server and Client

**Author:** Joseph DeMarco  
**Course:** Unix & C Programming  
**Project:** Final Project

## 1. Project Description

A TCP-based chat application using C. A server accepts multiple simultaneous client connections and manages user registration, chat rooms, message broadcasting, and private messaging.

One `server` executable is run to start the chat application, and clients connect by running the `client` executable. New users must register before they are permitted to access chat functionalities. Use the `/user <username>` command to register (e.g. `/user joe`).

## 2. Features Implemented

- TCP server listens for incoming connections on port **8000**.
- Multiple clients can connect simultaneously.
- Clients register with a unique username.
- Clients can send messages to other users in their current chat room.
- Messages include the sender's username and current room.
- Join and leave notifications are broadcast to room members.
- Clients can switch between predefined chat rooms:
  - General
  - Engineering
  - Software Developers
  - Support
  - Random
- Clients can send private messages to another connected user.
- Clients can list available rooms.
- Clients can list all connected, registered users.
- Clients can list users in their current room.
- Clients can view available commands using `/help`.
- The server detects disconnected clients and removes their connections and user information.
- Invalid commands and several invalid inputs produce error messages rather than terminating the server.

## 3. Commands

| Command | Description |
|---|---|
| `/user <username>` | Register with a username and join General |
| `/join <room name>` | Join or switch to a chat room |
| `/msg <username>: <message>` | Send a private message |
| `/rooms` | List available chat rooms |
| `/users` | List connected, registered users |
| `/users_in_my_room` | List users in the current room |
| `/help` | Display the help message |
| `<message>` | Send a message to everyone in the current room |

Users must register with `/user` before using chat functionality.

Room names must match the names displayed by `/rooms`. Room names containing spaces should be entered exactly as displayed.

## 4. Building the Program

To compile the `server` and `client` executables, run:

```bash
make
```
Remove the compiled executables, run:

```bash
make clean
```

## 5. Implementation Details

- **Sockets:** TCP sockets are used for communication between the server and clients.
- **`poll()`:** The server monitors the listening socket and all connected clients. The client monitors both standard input and its server socket.
- **Dynamic # of Users:** The server dynamically expands its arrays of poll file descriptors and connected-user information as additional clients connect.
- **Message handling:** The server distinguishes between regular chat messages and commands. Regular messages are delivered only to registered users in the sender's current room.
- **Private messaging:** The server looks up the recipient by username and sends the private message directly to that user's file descriptor.

## 6. Limitations

- Chat rooms are predefined and static. Users cannot create new rooms.
- Usernames must be unique.
- The server uses a simple message-handling approach. If a message exceeds the receive buffer size or arrives across multiple TCP receives, its chunks may be processed as separate messages rather than reconstructed into one complete line. Messages larger than the max message size are processed as separate messages, rather than dropped.

## 7. Demo and Testing

The following steps are useful for feature testing and demonstration:

### Chat setup:

1. Build the project with `make`.
1. Run the server.
1. Connect a few clients.
1. Validate that clients cannot use chat functionality before registering.
1. Register clients with unique usernames.
1. Test a non-unique username
1. Test messaging in the default **General** room.
1. Test very long message.

### Command use and further features:

1. Test invalid command
1. Test listing all connected users with `/users`.
1. Try to join non-existent room.
1. Test listing available rooms with `/rooms`.
1. Have a couple of clients join a different room using `/join <room name>`.
1. Test listing users in the current room with `/users_in_my_room`.
1. Test messaging in the new room and verify that messages are isolated between rooms.
1. Verify that room join and leave notifications are sent to the appropriate room members.
1. Test switching between rooms.
1. Enter an unknown command and verify that the client receives an error.
1. Test the `/help` command.
1. Try command with missing args, e.g. `/msg`

### Private messaging:

1. Test private messaging between users in different rooms with `/msg <username>: <message>`.
1. Attempt to send a private message to a nonexistent user and verify that an error is returned without affecting the server.

### Cleanup

1. Disconnect a client and verify that the server removes the user and continues running.
1. Look at server logs to show client connect, disconnect, messages, errors, and file descriptor re-use with new client after another disconnects.
1. Verify that the remaining clients can continue communicating.
1. Stop the server and clean up build outputs with `make clean`.

## 8. Contributions

**Joseph DeMarco:** Single developer project. Implemented server and client with internet research. All command inputs, project build resources, and documentation created by Joseph.