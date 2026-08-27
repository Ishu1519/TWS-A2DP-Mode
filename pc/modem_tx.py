#!/usr/bin/env python3
"""
modem_tx.py - Audio Transmitter CLI for TWS-A2DP-Modem

Sends text/binary commands across Bluetooth A2DP audio link by modulating them
into 3-tone ternary FSK.
"""

import sys
import argparse
import time
import numpy as np

try:
    import sounddevice as sd
except ImportError:
    sd = None

from audio_modem import (
    encode_packet,
    synthesize_audio,
    SAMPLE_RATE,
    FREQ_TONE_0,
    FREQ_TONE_1,
    FREQ_TONE_2,
    SYMBOL_DURATION_S,
    GUARD_DURATION_S,
    crc8
)

# Supported Receiver Timing Profiles
PROFILES = {
    "esp32": {
        "name": "ESP32 Reference Receiver",
        "symbol_duration": 0.12,  # 120 ms tone
        "guard_duration": 0.02,   # 20 ms gap
    },
    "uno": {
        "name": "Arduino Uno Non-Bluetooth Receiver",
        "symbol_duration": 0.18,  # 180 ms tone
        "guard_duration": 0.14,   # 140 ms gap
    }
}

def list_audio_devices():
    """Prints all available output audio devices."""
    if sd is None:
        print("[ERROR] sounddevice library not installed. Run: pip install -r requirements.txt")
        return
    print("\n--- Available Audio Output Devices ---")
    devices = sd.query_devices()
    for idx, dev in enumerate(devices):
        if dev['max_output_channels'] > 0:
            print(f"[{idx:2d}] {dev['name']} (Host: {sd.query_hostapis(dev['hostapi'])['name']})")
    print("--------------------------------------\n")

def transmit_packet(payload: str,
                    device_index: int = None,
                    save_wav: str = None,
                    volume: float = 0.85,
                    continuous_carrier: bool = True,
                    profile: str = "esp32",
                    symbol_duration: float = None,
                    guard_duration: float = None):
    """Encodes and plays a packet over audio output or saves to WAV."""
    if profile in PROFILES:
        prof_info = PROFILES[profile]
        tone_s = symbol_duration if symbol_duration is not None else prof_info["symbol_duration"]
        gap_s = guard_duration if guard_duration is not None else prof_info["guard_duration"]
        prof_name = prof_info["name"]
    else:
        tone_s = symbol_duration if symbol_duration is not None else SYMBOL_DURATION_S
        gap_s = guard_duration if guard_duration is not None else GUARD_DURATION_S
        prof_name = f"Custom ({profile})"

    data = payload.encode('utf-8')
    symbols = encode_packet(data)
    checksum = crc8(data)
    
    print(f"[*] Profile: {profile.upper()} ({prof_name})")
    print(f"[*] Timing: Tone={tone_s*1000:.0f}ms | Gap={gap_s*1000:.0f}ms | Total Symbol Period={(tone_s+gap_s)*1000:.0f}ms")
    print(f"[*] Payload: \"{payload}\" ({len(data)} bytes, CRC-8: 0x{checksum:02X})")
    print(f"[*] Total symbols: {len(symbols)} trits")
    
    lead_s = 0.5 if continuous_carrier else 0.1
    audio = synthesize_audio(
        symbols,
        sample_rate=SAMPLE_RATE,
        symbol_duration=tone_s,
        guard_duration=gap_s,
        amplitude=volume,
        carrier_lead_s=lead_s,
        carrier_trail_s=0.25
    )
    
    duration_s = len(audio) / SAMPLE_RATE
    effective_bps = (len(data) * 8.0) / duration_s
    print(f"[*] Audio generated: {duration_s:.2f}s | Effective Bitrate: ~{effective_bps:.2f} bps")

    if save_wav:
        from scipy.io import wavfile
        scaled = np.int16(audio * 32767)
        wavfile.write(save_wav, SAMPLE_RATE, scaled)
        print(f"[+] Saved waveform to: {save_wav}")

    if sd is not None and save_wav is None:
        try:
            print(f"[*] Transmitting over audio device {device_index if device_index is not None else 'Default'}...")
            sd.play(audio, samplerate=SAMPLE_RATE, device=device_index)
            sd.wait()
            print("[+] Transmission complete.")
        except Exception as e:
            print(f"[-] Playback error: {e}")

def main():
    parser = argparse.ArgumentParser(description="TWS-A2DP-Modem Audio Transmitter")
    parser.add_argument("command", nargs="?", default="PING", help="Command string to send (e.g. HELLO, PING, STATUS?, RELAY=1, MOTOR=120)")
    parser.add_argument("-d", "--device", type=int, default=None, help="Audio output device index (target your TWS Bluetooth earbud)")
    parser.add_argument("-l", "--list-devices", action="store_true", help="List available audio output devices")
    parser.add_argument("-v", "--volume", type=float, default=0.85, help="Audio amplitude (0.1 to 1.0, default: 0.85)")
    parser.add_argument("-o", "--output-wav", type=str, default=None, help="Save audio to .wav file instead of direct playback")
    parser.add_argument("-p", "--profile", choices=["esp32", "uno"], default="esp32",
                        help="Target receiver timing profile: 'esp32' (120ms tone / 20ms gap, default) or 'uno' (180ms tone / 140ms gap)")
    
    args = parser.parse_args()

    if args.list_devices:
        list_audio_devices()
        return

    transmit_packet(
        payload=args.command,
        device_index=args.device,
        save_wav=args.output_wav,
        volume=args.volume,
        profile=args.profile
    )

if __name__ == "__main__":
    main()
