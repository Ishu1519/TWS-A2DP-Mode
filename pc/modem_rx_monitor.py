#!/usr/bin/env python3
"""
modem_rx_monitor.py - Serial Monitor and Diagnostic Decoder for TWS-A2DP-Modem

Reads serial output from the reference ESP32 receiver, prints colorized logs,
and calculates live Packet Error Rate (PER) and CRC success rates.
"""

import sys
import argparse
import time

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    serial = None

def list_serial_ports():
    if serial is None:
        print("[ERROR] pyserial not installed. Run: pip install pyserial")
        return
    ports = list_ports.comports()
    print("\n--- Available Serial (COM) Ports ---")
    for p in ports:
        print(f"  {p.device:10s} - {p.description}")
    print("------------------------------------\n")

def monitor_stream(port: str, baud: int = 115200):
    if serial is None:
        print("[ERROR] pyserial not installed.")
        return
    
    print(f"[*] Opening {port} at {baud} baud...")
    try:
        ser = serial.Serial(port, baud, timeout=0.1)
    except Exception as e:
        print(f"[-] Failed to open {port}: {e}")
        return

    print("[*] Listening for TWS-A2DP-Modem packets. Press Ctrl+C to stop.\n")
    total_packets = 0
    crc_ok = 0
    crc_err = 0

    try:
        while True:
            line = ser.readline().decode('utf-8', errors='replace').strip()
            if line:
                if "[SUCCESS]" in line:
                    total_packets += 1
                    crc_ok += 1
                    print(f"\033[92m{line}\033[0m")
                elif "[CRC ERROR]" in line or "Frame dropped" in line:
                    total_packets += 1
                    crc_err += 1
                    print(f"\033[91m{line}\033[0m")
                elif "[COMMAND EXEC]" in line or "[RESP]" in line or "[ACTION]" in line:
                    print(f"\033[96m{line}\033[0m")
                else:
                    print(line)
                    
            time.sleep(0.005)
    except KeyboardInterrupt:
        print("\n\n--- Session Statistics ---")
        print(f"Total Packets: {total_packets}")
        print(f"CRC OK:        {crc_ok}")
        print(f"CRC Errors:    {crc_err}")
        per = (crc_err / total_packets * 100.0) if total_packets > 0 else 0.0
        print(f"Packet Error Rate (PER): {per:.2f}%")
        ser.close()

def main():
    parser = argparse.ArgumentParser(description="TWS-A2DP-Modem Serial Monitor")
    parser.add_argument("-p", "--port", type=str, default=None, help="Serial COM port (e.g. COM3 or /dev/ttyUSB0)")
    parser.add_argument("-b", "--baud", type=int, default=115200, help="Baud rate (default: 115200)")
    parser.add_argument("-l", "--list-ports", action="store_true", help="List available COM ports")
    args = parser.parse_args()

    if args.list_ports or args.port is None:
        list_serial_ports()
        if args.port is None:
            print("Please specify a port with -p <PORT>")
            return

    monitor_stream(args.port, args.baud)

if __name__ == "__main__":
    main()
