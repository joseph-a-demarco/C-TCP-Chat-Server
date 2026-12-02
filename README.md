The core functionality requirements of the chat program will include:

•	TCP server, listens for incoming connections.

•	Multiple clients can connect simultaneously.

•	Clients choose a username.

•	Clients can send messages to everyone in a common chat room.

•	Clients can disconnect gracefully.

•	Server broadcasts join and leave notifications.

These features are under consideration to fulfill the chat-room and private-messaging aspects of the example topic. These are up for discussion considering the individual project and short time frame. One or more of these could be included in the above “Core Functionality” with consideration of how much difficulty or how much time each feature would add:

•	(Likely addition) Multiple chat rooms (e.g., general, engineering, random).

o	Predefined, static chat rooms to be joined

•	Clients can join and leave rooms.

•	Messages are broadcast only to members of the same room.

•	Clients can send private messages to another connected user

•	Users can list available rooms.


For the scope - your core list plus static rooms, joining/leaving a room, messages only to the same room, private messages & list rooms.

happy path only is not enough, do not need to defend against attackers, but server must survive a line that is too long, an unknown command, a private message to a user who does not exist and so on

Either threads or select() is fine

source files, Makefile and README.txt

C programs must compile with no warnings or errors using: gcc -Wall -Wextra (add -pthread if you use threads)

Each source file must start with a comment containing your names and a description.

System calls or the concurrency, meaning processes, pipes, signals, sockets or threads. 


Sockets are on 18 Nov and threads on 2 Dec. If your topic needs threads dont wait until the lecture, start with pthreads(7).

Use the C library, system calls and bash commands, ask me first if you want anything else. Do not use system() or popen().

The program must handle bad input, and a client that goes away in the middle, without crashing. Errors print a message to stderr. No zombies, no leaked file descriptors, no data races.

README.txt: what works, what doesnt, how to build and run it, how you tested it, and who did what.



References: socket(7), ip(7), unix(7), pthreads(7), pthread_create(3), sigaction(2), K&R ch. 8, UPE ch. 7