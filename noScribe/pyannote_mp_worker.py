import importlib.resources as impres
import os
import platform
import traceback

import torchaudio

if platform.system() == "Darwin" and platform.machine() == "x86_64":
    os.environ.setdefault("OMP_NUM_THREADS", "1")
    os.environ.setdefault("MKL_NUM_THREADS", "1")
    os.environ.setdefault("MKL_THREADING_LAYER", "GNU")
    os.environ.setdefault("KMP_DUPLICATE_LIB_OK", "TRUE")  # temp workaround for iomp5 dup

def _load_audio_tensor(audio_file, torch):
    """Load the (already converted) audio into a (channels, samples) float32
    tensor and its sample rate.

    noScribe always hands us a 16 kHz mono WAV, so we read it directly with the
    standard `wave` module. This avoids depending on a torchaudio audio backend
    (soundfile / torchcodec / ffmpeg), which is not reliably present in the
    frozen Windows build and made speaker recognition fail there. Falls back to
    torchaudio for anything that is not a plain PCM WAV.
    """
    import wave
    import numpy as np
    try:
        with wave.open(audio_file, "rb") as wf:
            sr = wf.getframerate()
            n_channels = wf.getnchannels()
            sampwidth = wf.getsampwidth()
            raw = wf.readframes(wf.getnframes())
        if sampwidth == 2:
            data = np.frombuffer(raw, dtype=np.int16).astype(np.float32) / 32768.0
        elif sampwidth == 4:
            data = np.frombuffer(raw, dtype=np.int32).astype(np.float32) / 2147483648.0
        elif sampwidth == 1:
            data = (np.frombuffer(raw, dtype=np.uint8).astype(np.float32) - 128.0) / 128.0
        else:
            raise RuntimeError(f"Unsupported WAV sample width: {sampwidth}")
        if n_channels > 1:
            data = data.reshape(-1, n_channels).T  # -> (channels, samples)
        else:
            data = data.reshape(1, -1)
        return torch.from_numpy(np.ascontiguousarray(data)), sr
    except Exception:
        # not a plain WAV (or reading failed): fall back to torchaudio
        import torchaudio
        return torchaudio.load(audio_file)


def pyannote_proc_entrypoint(args: dict, q):
    """Runs diarization in a child process and streams progress/logs.
    Messages:
      {"type":"log","level":"info|warn|error|debug","msg":str}
      {"type":"progress","step":str,"pct":int}
      {"type":"result","ok":True,"segments":[{"start":ms,"end":ms,"label":str}]}
      {"type":"result","ok":False,"error":str,"trace":str}
    """
    device = ''
    try:
        import torch
        if platform.system() == "Darwin" and platform.machine() == "x86_64":
           torch.set_num_threads(1)        
        from pyannote.audio import Pipeline

        def plog(level, msg):
            try:
                q.put({"type": "log", "level": level, "msg": str(msg)})
            except Exception:
                pass

        class SimpleProgressHook:
            def __init__(self):
                self.step_name = None

            def __enter__(self):
                return self

            def __exit__(self, *exc):
                return False

            def __call__(self, step_name, step_artifact, file=None, total=None, completed=None):
                if completed is None:
                    completed = total = 1
                pct = int(completed / total * 100) if total else 100
                if pct > 100:
                    pct = 100
                try:
                    q.put({"type": "progress", "step": str(step_name), "pct": pct})
                except Exception:
                    pass

        audio_file = args.get("audio_path")
        num_speakers = args.get("num_speakers")
        if not os.path.exists(audio_file):
            raise FileNotFoundError(audio_file)

        plog("debug", "Subprocess (diarize) started. Initializing PyAnnote pipeline...")
        
        # determine xpu
        device = args.get("device", "")
        if device != 'cpu':
            if platform.system() == "Darwin":  # MAC
                device = 'mps' if platform.mac_ver()[0] >= '12.3' and torch.backends.mps.is_available() else 'cpu'
            elif platform.system() in ('Windows', 'Linux'):
                try:
                    device = 'cuda' if torch.cuda.is_available() and torch.cuda.device_count() > 0 else 'cpu'
                except:
                    device = 'cpu'
            else:
                raise Exception('Platform not supported yet.')

        # "pyannote_legacy" is the classic pipeline (pyannote 3.x segmentation +
        # wespeaker embedding with agglomerative clustering, like noScribe 0.6.x);
        # the new VBx pipeline produces fragmented, overlapping micro-segments on
        # some recordings
        pipeline_pkg = "pyannote_legacy" if args.get("legacy_pipeline") else "pyannote"
        plog("debug", f"Using diarization pipeline: {pipeline_pkg}")
        with impres.as_file(impres.files(pipeline_pkg)) as mypath:
            pipeline = Pipeline.from_pretrained(mypath)
        waveform, sample_rate = _load_audio_tensor(audio_file, torch)
        pipeline.to(torch.device(device))

        seg_list = []
        with SimpleProgressHook() as hook:
            if num_speakers is not None:
                diarization = pipeline({"waveform": waveform, "sample_rate": sample_rate}, hook=hook, num_speakers=num_speakers)
            else:
                diarization = pipeline({"waveform": waveform, "sample_rate": sample_rate}, hook=hook)

        # pyannote 4 pipelines return an object with .speaker_diarization,
        # the legacy pipeline returns the Annotation directly
        annotation = getattr(diarization, "speaker_diarization", diarization)
        try:
            turns = annotation.itertracks(yield_label=True)
            for turn, _, speaker in turns:
                seg_list.append({
                    'start': int(turn.start * 1000),
                    'end': int(turn.end * 1000),
                    'label': speaker,
                })
        except AttributeError:
            for turn, speaker in diarization.speaker_diarization:
                seg_list.append({
                    'start': int(turn.start * 1000),
                    'end': int(turn.end * 1000),
                    'label': speaker,
                })

        try:
            q.put({"type": "result", "ok": True, "segments": seg_list})
        except Exception:
            pass

    except Exception as e:
        try:
            error_str = f"{type(e).__name__}: {e}"
            error_str += f' (device_{device[:3]})' # device_cpu or device_cud or device_mps
            q.put({
                "type": "result",
                "ok": False,
                "error": error_str,
                "trace": traceback.format_exc(),
            })
        except Exception:
            pass

