"""Loudness normalization of the working audio before transcription.

Very quiet recordings are recognized poorly. This raises the level of a quiet
16-bit WAV so speech is loud enough, using a robust peak (99th percentile of
the active samples) so that occasional loud spikes (a cough, a bump) do not
prevent quiet speech from being boosted. It only ever raises the level, never
lowers it, and clips the rare over-shoots.
"""
import logging
import wave

logger = logging.getLogger(__name__)


def normalize_wav(path, target_speech=0.72, knee=0.85, ceiling=0.98,
                  min_gain_change=0.05, max_gain=20.0) -> float:
    """Normalize the loudness of a 16-bit PCM WAV file in place.

    Returns the gain factor that was applied (1.0 means the file was left
    unchanged because it is already loud enough or too short/quiet to judge).
    """
    import numpy as np

    with wave.open(path, "rb") as wf:
        if wf.getsampwidth() != 2:
            return 1.0  # only handle 16-bit PCM (what noScribe produces)
        sample_rate = wf.getframerate()
        n_channels = wf.getnchannels()
        raw = wf.readframes(wf.getnframes())

    if not raw:
        return 1.0

    x = np.frombuffer(raw, dtype=np.int16).astype(np.float32) / 32768.0

    active = np.abs(x[np.abs(x) > 0.005])  # ignore near-silence
    if active.size < 100:
        return 1.0

    # Gain is based on the TYPICAL speech level (95th percentile of the active
    # samples), not on the loudest sample. So a single loud outlier (a cough, a
    # bump) does not prevent quiet speech from being boosted.
    speech_level = float(np.percentile(active, 95))
    if speech_level < 1e-4:
        return 1.0

    gain = min(target_speech / speech_level, max_gain)
    if gain <= 1.0 + min_gain_change:
        return 1.0  # already loud enough – leave it untouched

    y = x * gain

    # Soft limiter: the loud outlier (now boosted along with the speech) would
    # exceed full scale. Instead of hard-clipping it (which distorts it into a
    # flat-topped square wave that the speech detector mistakes for non-speech),
    # round the peaks off smoothly with a tanh curve. Speech below the knee is
    # untouched; only the loud transient is gently tamed.
    ay = np.abs(y)
    over = ay > knee
    if np.any(over):
        s = np.sign(y[over])
        y[over] = s * (knee + (ceiling - knee) * np.tanh((ay[over] - knee) / (ceiling - knee)))
    np.clip(y, -1.0, 1.0, out=y)  # numerical safety; tanh already stays < ceiling
    out = (y * 32767.0).astype(np.int16).tobytes()

    with wave.open(path, "wb") as wf:
        wf.setnchannels(n_channels)
        wf.setsampwidth(2)
        wf.setframerate(sample_rate)
        wf.writeframes(out)

    return gain
