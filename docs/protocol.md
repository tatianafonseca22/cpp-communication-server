# Communication Protocol

## Overview

The communication server uses TCP for reliable message communication and UDP for device telemetry.

A custom application-layer protocol was implemented on top of TCP to support message framing, acknowledgment, retransmission and duplicate detection.

## TCP Message Format

Each message follows this format:

```
MSG|message_id|content\n
```

| Field | Description |
|---|---|
| MSG | Identifies the message type |
| message_id | Unique 32-character hexadecimal message ID |
| content | Message entered by the user |
| \n | Newline character marking the end of the message |

The client automatically generates the message ID and formats the message before transmission.

## Acknowledgment Format

The server responds using the following format:

```
ACK|message_id\n
```

The client verifies that the acknowledgment contains the same ID as the original message.

TCP provides reliable and ordered byte delivery, but an application-level acknowledgment is needed to confirm that the server has successfully stored the message.

## Message Framing

TCP is a byte-stream protocol and does not preserve individual message boundaries.

Both the client and server use newline characters to identify complete messages. Incoming data is accumulated in a buffer until a complete message is available.

## Reconnection and Retransmission

When a connection fails, the client attempts to reconnect using exponential backoff.

The retry delay starts at one second and increases to a maximum of 30 seconds.

Unacknowledged messages are retransmitted using their original message IDs.

## Duplicate Detection

The server stores messages in a SQLite database where the message ID is the primary key.

When a message arrives, the server handles it according to the following conditions:

| Condition | Server behavior |
|---|---|
| New message ID | Store message and send ACK |
| Existing ID with matching content | Skip insertion and send ACK |
| Existing ID with different content | Reject message without ACK |
| Database error | Do not send ACK |

This prevents duplicate database records when messages are retransmitted.

## Persistent Message Recovery

The client stores each outgoing message in `outbox.db` before transmission.

The server stores received messages in `messages.db` before acknowledging them.

Once the client receives a matching acknowledgment, the pending message is removed from its outbox.

If the client terminates before receiving or processing an acknowledgment, the pending message can be recovered and retransmitted when the client restarts.

## UDP Telemetry

UDP is used to transmit device telemetry independently of TCP communication.

Example datagram:

```
device=001,battery=87,signal=-65,status=ONLINE
```

UDP does not guarantee delivery, ordering or retransmission. The current implementation receives and logs telemetry without application-level acknowledgments.

## Current Limitations

- No encryption or authentication
- No application-level acknowledgment timeout
- One pending message per client outbox
- No maximum TCP message size enforced
- UDP telemetry is not validated or stored persistently

The protocol is currently intended for learning and experimentation rather than production deployment.