# Sample UART Logs & Packet Decodes

This document provides sample serial monitor captures from the ESP32 reference receiver during live test transmissions.

---

## 1. Receiver Startup & Banner

```text
=================================================
   TWS-A2DP-Modem : Reference ESP32 Receiver
   Sampling: ~5.8 kHz | Tones: 700/1100/1700 Hz
   Symbol Duration: 140 ms | Modulation: 3-FSK
=================================================
```

---

## 2. Command Decoding: `HELLO`

```text
[MODEM RX] Preamble sync locked. Decoding length...
[MODEM RX] Payload length: 5 bytes. Decoding payload...
[MODEM RX] Payload complete. Reading CRC-8...
[MODEM RX] [SUCCESS] Packet #1 CRC Match (0x35). Length=5
[COMMAND EXEC] Received command: "HELLO"
  -> [RESP] HELLO_ACK: TWS Modem Ready
```

---

## 3. Command Decoding: `PING`

```text
[MODEM RX] Preamble sync locked. Decoding length...
[MODEM RX] Payload length: 4 bytes. Decoding payload...
[MODEM RX] Payload complete. Reading CRC-8...
[MODEM RX] [SUCCESS] Packet #2 CRC Match (0x1F). Length=4
[COMMAND EXEC] Received command: "PING"
  -> [RESP] PONG
```

---

## 4. Command Decoding: `STATUS?`

```text
[MODEM RX] Preamble sync locked. Decoding length...
[MODEM RX] Payload length: 7 bytes. Decoding payload...
[MODEM RX] Payload complete. Reading CRC-8...
[MODEM RX] [SUCCESS] Packet #3 CRC Match (0xD8). Length=7
[COMMAND EXEC] Received command: "STATUS?"
  -> [RESP] STAT: PKT_TOTAL=3 PKT_OK=3 PER=0.0%
```

---

## 5. Generic Action Commands: `RELAY=1` & `MOTOR=120`

```text
[MODEM RX] Preamble sync locked. Decoding length...
[MODEM RX] Payload length: 7 bytes. Decoding payload...
[MODEM RX] Payload complete. Reading CRC-8...
[MODEM RX] [SUCCESS] Packet #4 CRC Match (0x9E). Length=7
[COMMAND EXEC] Received command: "RELAY=1"
  -> [ACTION] Set generic relay state to 1

[MODEM RX] Preamble sync locked. Decoding length...
[MODEM RX] Payload length: 9 bytes. Decoding payload...
[MODEM RX] Payload complete. Reading CRC-8...
[MODEM RX] [SUCCESS] Packet #5 CRC Match (0xD9). Length=9
[COMMAND EXEC] Received command: "MOTOR=120"
  -> [ACTION] Set generic motor channel value to 120
```
