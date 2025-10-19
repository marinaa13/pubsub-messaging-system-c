# TCP/UDP Publish–Subscribe Messaging System

A distributed **publish–subscribe system** built in C++ that enables UDP publishers to broadcast messages on named topics and TCP clients to subscribe, unsubscribe, and receive updates in real time.  
Implements reliable message delivery, wildcard topic filtering, and dynamic client management.

---

## Overview
The system consists of:
- A **server** that handles UDP publishers and TCP subscribers.
- A **TCP client** (`subscriber`) that connects to the server, subscribes to topics, and receives live updates.
- Shared headers and utility libraries for consistent protocol and error handling.

**Language:** C++  
**Focus:** Network programming, TCP/UDP sockets, multiplexed I/O with `poll()`, and custom message serialization.

---

## Features

### Server
- Handles simultaneous TCP and UDP communication using `poll()`.
- Manages **multiple subscribers** with unique IDs and **reconnections**.
- Forwards UDP messages to TCP clients based on **topic subscriptions**.
- Supports **wildcards** in topic matching:
  - `+` for single-level matching (e.g., `weather/+`)
  - `*` for multi-level matching (e.g., `weather/*`)
- Processes and validates client commands:
  - `CONNECT`, `SUBSCRIBE`, `UNSUBSCRIBE`, and `DISCONNECT`.
- Sends `SUBSCRIBE_ACK`, `UNSUBSCRIBE_ACK`, and `POST` messages.
- Gracefully terminates on the `exit` command from STDIN.

### Client
- Connects to the server via TCP and identifies itself with a unique ID.
- Supports commands:
  ```bash
  subscribe <topic>
  unsubscribe <topic>
  exit
  ```
- Receives messages from the server and prints them in the format:
    ```
    <publisher_ip>:<publisher_port> - <topic> - <TYPE> - <value>
    ```

- Decodes message types:

    - INT – signed 32-bit integer

    - SHORT_REAL – 16-bit fixed-point with 2 decimals

    - FLOAT – signed float with exponent

    - STRING – plain text

--- 

### Common and Helper Modules

- common.cpp / common.h – robust send_all() and recv_all() wrappers for complete socket transmission.

- helpers.h – error handling macro DIE() and general includes.

- headers.h – shared protocol definitions and message structures (udp_message, tcp_message, tcp_client).

---

## Learning Outcomes

- Implemented a multi-protocol network application combining TCP and UDP communication.

- Learned to handle poll-based multiplexing for concurrent I/O.

- Designed a binary message protocol for structured data transmission.

- Gained experience with error checking, packet parsing, and wildcard topic filtering.