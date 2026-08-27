#!/usr/bin/env python3
"""
modem_cli.py - Interactive Command Shell for TWS-A2DP-Modem

Provides an interactive console to send standard protocol commands and arbitrary
strings over Bluetooth A2DP audio.
"""

import sys
import argparse
from modem_tx import transmit_packet, list_audio_devices

BANNER = """
========================================================================
           TWS-A2DP-Modem : Interactive Transmitter Console
   "Turn a dead TWS earbud into a DIY Bluetooth MCU data module"
========================================================================
Available Built-in Demo Commands:
  [1] HELLO      - Handshake test
  [2] PING       - Round-trip ping
  [3] STATUS?    - Query MCU telemetry & CRC stats
  [4] RELAY=1    - Generic binary state high
  [5] RELAY=0    - Generic binary state low
  [6] MOTOR=120  - Generic channel throttle value
  [7] list       - List available audio devices
  [8] quit       - Exit console
Or type any arbitrary ASCII string to transmit!
------------------------------------------------------------------------
"""

def interactive_loop(device_index: int = None, volume: float = 0.85, profile: str = "esp32"):
    print(BANNER)
    while True:
        try:
            line = input("TWS-Modem> ").strip()
            if not line:
                continue
            if line.lower() in ("quit", "exit", "q"):
                print("Exiting.")
                break
            if line.lower() == "list":
                list_audio_devices()
                continue
            
            # Map numeric shortcuts
            shortcuts = {
                "1": "HELLO",
                "2": "PING",
                "3": "STATUS?",
                "4": "RELAY=1",
                "5": "RELAY=0",
                "6": "MOTOR=120"
            }
            cmd_to_send = shortcuts.get(line, line)
            
            transmit_packet(payload=cmd_to_send, device_index=device_index, volume=volume, profile=profile)
            print()
        except KeyboardInterrupt:
            print("\nInterrupted.")
            break
        except Exception as e:
            print(f"[-] Error: {e}")

def main():
    parser = argparse.ArgumentParser(description="TWS-A2DP-Modem Interactive Console")
    parser.add_argument("-d", "--device", type=int, default=None, help="Audio output device index")
    parser.add_argument("-v", "--volume", type=float, default=0.85, help="Playback volume (0.1 to 1.0)")
    parser.add_argument("-p", "--profile", choices=["esp32", "uno"], default="esp32",
                        help="Target receiver timing profile: 'esp32' (default) or 'uno'")
    args = parser.parse_args()

    interactive_loop(device_index=args.device, volume=args.volume, profile=args.profile)

if __name__ == "__main__":
    main()
