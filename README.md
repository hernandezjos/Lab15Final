# Lab 15 Final – TCP Server/Client Chat Application

**Author:** Joey Hernandez  
**Course:** CPE2600 111 

## Description

This project is a TCP chat application that allows multiple clients to communicate through one server. It was created by modifying the client-server Bank account project for Lab 14 to allow up to 10 users and creates a log file of the chat with timestamps.

## Changes from Lab 14

- Replaced the banking functionality with a chat system.
- Added `poll()` to monitor multiple client connections at the same time.
- Added `getifaddrs()` to display available network interfaces and IPv4 addresses
- Added usernames, and chat logging.

## Compiling and Running

Compile both programs using:

```bash
make clean
make
```

Start the server:

```bash
./ChatServer
```

Connect a client using the server's IP address:

```bash
./ChatClient 127.0.0.1
```
## Usage

- `/help` – Displays available commands.
- `/quit` – Disconnects from the server.

All other text entered is sent as a chat message.

## Sample output

![ChatServer test run](lab15-1.png)
![ChatClient1 test run](lab15-2.png)
![ChatClient2 test run](lab15-3.png)
![Chat log test ouput](lab15-4.png)


## Files

- `ChatServer.c` – Handles client connections, message broadcasting, and logging.
- `ChatClient.c` – Connects to the server and sends/receives messages.
- `Makefile` – Compiles the programs.
- `.gitignore` – gitignore file
- `chat.log` – Stores chat messages and connection events.