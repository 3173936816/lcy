# lcy

A C++11 header-only networking library: `lcy::asio` provides sockets and an event loop; `lcy::bytra` builds protocol codecs on top of it.

## Language

### WebSocket protocol

**Frame**:
The wire-level unit of a WebSocket connection: FIN and reserved bits, an opcode, a length, an optional mask, and a payload.
_Avoid_: packet, chunk

**Message**:
An application-level unit exchanged over WebSocket, carried by one or more **Frames**. **Text message** and **Binary message** are the data-carrying kinds; a **Control frame** is not a message.
_Avoid_: packet, payload

**Control frame**:
A **Frame** with the ping, pong, or close opcode. It is never fragmented, carries at most 125 bytes, and may appear between the **Frames** of a fragmented **Message**.
_Avoid_: control message, out-of-band frame

**Fragmentation**:
Splitting one **Message** across several **Frames** using FIN=0 and continuation opcodes.
_Avoid_: chunking, splitting

**Handshake**:
The HTTP/1.1 exchange that turns an HTTP connection into a WebSocket connection, consisting of an **Upgrade request** and an **Upgrade response**.
_Avoid_: opening handshake

**Upgrade request**:
The HTTP/1.1 request that starts a **Handshake**, carrying the `Upgrade: websocket` header.
_Avoid_: handshake request

**Upgrade response**:
The HTTP/1.1 101 response that completes a **Handshake**.
_Avoid_: handshake response

**Subprotocol**:
An application protocol layered over WebSocket, selected during the **Handshake** via `Sec-WebSocket-Protocol`.
_Avoid_: protocol, ws protocol

**Client**:
The WebSocket endpoint that sends the **Handshake** request, masks its outgoing **Frames**, and rejects masked incoming **Frames**.
_Avoid_: initiator, requester

**Server**:
The WebSocket endpoint that answers the **Handshake**, sends unmasked **Frames**, and rejects unmasked incoming **Frames**.
_Avoid_: acceptor, listener

**Text message**:
A **Message** whose payload must be valid UTF-8.
_Avoid_: string message

**Binary message**:
A **Message** whose payload is arbitrary bytes.
_Avoid_: blob, raw message

**Close code**:
The two-byte status code carried by a close **Control frame**, stating why the endpoint is closing.
_Avoid_: error code, status
