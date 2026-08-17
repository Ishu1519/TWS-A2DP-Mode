#!/usr/bin/env python3
"""
audio_modem.py - Core Modulation and Packet Framing Engine for TWS-A2DP-Modem

Provides audio tone generation, ternary base-3 encoding, CRC-8 generation,
and packet serialization compatible with the firmware Goertzel demodulator.
"""

import numpy as np
from typing import List, Tuple

# Physical layer frequencies
FREQ_TONE_0 = 700.0   # Symbol 0 (Hz)
FREQ_TONE_1 = 1100.0  # Symbol 1 (Hz)
FREQ_TONE_2 = 1700.0  # Symbol 2 (Hz) - Sync / Carrier / End Marker

# Audio parameters
SAMPLE_RATE = 44100   # Standard PC/Phone A2DP output DAC sample rate
SYMBOL_DURATION_S = 0.12  # 120 ms per ternary symbol
GUARD_DURATION_S  = 0.02  # 20 ms inter-symbol silence/ramp (to minimize ISI)

# Preamble sync pattern (Symbol indices)
SYNC_PATTERN = [2, 0, 1, 0, 1, 2]

def crc8(data: bytes) -> int:
    """Calculates CRC-8 (polynomial 0x07, init 0x00) matching firmware implementation."""
    crc = 0x00
    for byte in data:
        crc ^= byte
        for _ in range(8):
            if crc & 0x80:
                crc = ((crc << 1) ^ 0x07) & 0xFF
            else:
                crc = (crc << 1) & 0xFF
    return crc

def byte_to_trits(val: int) -> List[int]:
    """Converts an 8-bit byte into 6 ternary trits (two 4-bit nibbles -> 3 trits each)."""
    hi = (val >> 4) & 0x0F
    lo = val & 0x0F
    
    # 3 trits for high nibble
    t_hi = [(hi // 9) % 3, (hi // 3) % 3, hi % 3]
    # 3 trits for low nibble
    t_lo = [(lo // 9) % 3, (lo // 3) % 3, lo % 3]
    
    return t_hi + t_lo

def trits_to_byte(trits: List[int]) -> int:
    """Reconstructs an 8-bit byte from 6 ternary trits."""
    if len(trits) != 6:
        raise ValueError("Exactly 6 trits required for 1 byte")
    hi = trits[0] * 9 + trits[1] * 3 + trits[2]
    lo = trits[3] * 9 + trits[4] * 3 + trits[5]
    return ((hi & 0x0F) << 4) | (lo & 0x0F)

def encode_packet(payload: bytes) -> List[int]:
    """Encodes a payload byte-string into a complete sequence of ternary symbols."""
    if len(payload) > 64:
        raise ValueError("Max payload size is 64 bytes")
    
    symbols = []
    # 1. Preamble sync
    symbols.extend(SYNC_PATTERN)
    
    # 2. Length byte (6 trits)
    symbols.extend(byte_to_trits(len(payload)))
    
    # 3. Payload bytes (6 trits each)
    for b in payload:
        symbols.extend(byte_to_trits(b))
        
    # 4. CRC-8 byte (6 trits)
    checksum = crc8(payload)
    symbols.extend(byte_to_trits(checksum))
    
    # 5. End marker (Symbol 2 burst)
    symbols.append(2)
    
    return symbols

def synthesize_audio(symbols: List[int],
                     sample_rate: int = SAMPLE_RATE,
                     symbol_duration: float = SYMBOL_DURATION_S,
                     guard_duration: float = GUARD_DURATION_S,
                     amplitude: float = 0.85,
                     carrier_lead_s: float = 0.4,
                     carrier_trail_s: float = 0.2) -> np.ndarray:
    """
    Synthesizes a continuous audio waveform representing the symbol stream.
    Includes persistent carrier tone (1700 Hz) to prevent A2DP sleep/codec ramp latency.
    """
    freq_map = {0: FREQ_TONE_0, 1: FREQ_TONE_1, 2: FREQ_TONE_2}
    audio_chunks = []
    
    # 1. Leading carrier tone (wakes up A2DP SBC decoder & locks AGC)
    if carrier_lead_s > 0:
        t_lead = np.linspace(0, carrier_lead_s, int(sample_rate * carrier_lead_s), endpoint=False)
        audio_chunks.append(amplitude * 0.5 * np.sin(2 * np.pi * FREQ_TONE_2 * t_lead))
        
    # 2. Modulate symbol stream with smooth cosine window transitions
    for sym in symbols:
        freq = freq_map[sym]
        n_samples = int(sample_rate * symbol_duration)
        t = np.linspace(0, symbol_duration, n_samples, endpoint=False)
        
        # Continuous tone
        wave = amplitude * np.sin(2 * np.pi * freq * t)
        
        # Smooth 5ms Tukey/Hann fade on symbol edges to prevent high-frequency spectral splatter
        fade_len = int(sample_rate * 0.005)
        if fade_len > 0 and 2 * fade_len < n_samples:
            window = np.ones(n_samples)
            fade = 0.5 * (1 - np.cos(np.pi * np.arange(fade_len) / fade_len))
            window[:fade_len] = fade
            window[-fade_len:] = fade[::-1]
            wave *= window
            
        audio_chunks.append(wave)
        
        # Optional guard interval
        if guard_duration > 0:
            n_guard = int(sample_rate * guard_duration)
            audio_chunks.append(np.zeros(n_guard))
            
    # 3. Trailing carrier tone
    if carrier_trail_s > 0:
        t_trail = np.linspace(0, carrier_trail_s, int(sample_rate * carrier_trail_s), endpoint=False)
        audio_chunks.append(amplitude * 0.5 * np.sin(2 * np.pi * FREQ_TONE_2 * t_trail))
        
    return np.concatenate(audio_chunks).astype(np.float32)
