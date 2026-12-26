# cpp-communication-server 

TCP and UDP communication between a server and clients, written in C++ for Linux. 

## Why I built this 

I wanted to better understand how devices communicate over a network and how a server handles multiple connections at the same time. I also wanted to improve my C++ skills and get more hands-on experience with network programming, multithreading and resource management in Linux. 

## Features 
- Persistent TCP connections 
- Concurrent client handling 
- Message framing and acknowledgment 
- UDP device telemetry 
- Thread synchronization using mutexes 
- Resource management and graceful shutdown 

## Build Requirements: 
- CMake 3.16 or later 
- C++17 compiler 
- Linux 

```bash cmake -S . -B build cmake --build build ``` 

## Usage Run the server: 

```bash ./build/server ``` 

Run the TCP client: 

```bash ./build/client ``` 

Run the UDP client: 

```bash ./build/udp_client ``` 

