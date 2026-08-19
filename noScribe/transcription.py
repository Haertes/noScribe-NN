import dataclasses
import importlib.resources as impres
import logging
import shutil
from pathlib import Path

logger = logging.getLogger(__name__)

DIR_PACKAGE_MODELS = "models"

# Whisper models are not bundled with the (small) app download; they are
# fetched from Hugging Face into the user model directory on first use.
WHISPER_MODEL_REPOS = {
    "precise": {"repo": "mobiuslabsgmbh/faster-whisper-large-v3-turbo", "subfolder": None},
    "fast": {"repo": "mukowaty/faster-whisper-int8", "subfolder": "faster-whisper-large-v3-turbo-int8"},
}
# required files for a usable faster-whisper model directory
_MODEL_REQUIRED_FILES = ("model.bin", "config.json", "tokenizer.json", "vocabulary.json")


def get_model_download_size(name: str) -> int:
    """Total download size of a whisper model in bytes (0 if unknown)."""
    info = WHISPER_MODEL_REPOS.get(name)
    if not info:
        return 0
    try:
        from huggingface_hub import HfApi
        model_info = HfApi().model_info(info["repo"], files_metadata=True)
        prefix = (info["subfolder"] + "/") if info["subfolder"] else ""
        return sum(s.size for s in model_info.siblings
                   if s.size and s.rfilename.startswith(prefix)
                   and (not info["subfolder"] or "/" not in s.rfilename[len(prefix):]))
    except Exception:
        return 0


def is_model_installed(name: str, model_root: Path) -> bool:
    """True if a usable model directory exists under model_root."""
    d = Path(model_root) / name
    return d.is_dir() and (d / "model.bin").exists()


def download_whisper_model(name: str, model_root: Path, should_cancel=None) -> Path:
    """Download a whisper model from Hugging Face into model_root/<name>.

    Only the files needed by faster-whisper are fetched. For repos where the
    model lives in a subfolder, the files are flattened into the target dir.
    Returns the model directory. Raises on failure.
    """
    info = WHISPER_MODEL_REPOS.get(name)
    if not info:
        raise ValueError(f"Unknown whisper model: {name}")
    from huggingface_hub import snapshot_download

    dest = Path(model_root) / name
    dest.mkdir(parents=True, exist_ok=True)

    if info["subfolder"]:
        patterns = [f"{info['subfolder']}/*"]
    else:
        patterns = list(_MODEL_REQUIRED_FILES) + ["preprocessor_config.json"]

    tmp_dir = Path(model_root) / (name + ".download")
    if tmp_dir.exists():
        shutil.rmtree(tmp_dir, ignore_errors=True)

    snapshot_download(
        repo_id=info["repo"],
        allow_patterns=patterns,
        local_dir=str(tmp_dir),
    )

    if should_cancel and should_cancel():
        shutil.rmtree(tmp_dir, ignore_errors=True)
        raise InterruptedError("Download canceled")

    # move the files (flattening the subfolder if any) into dest
    src_dir = tmp_dir / info["subfolder"] if info["subfolder"] else tmp_dir
    for f in src_dir.iterdir():
        if f.is_file():
            # strip a possible "<subfolder>_" prefix some mirrors use
            target_name = f.name
            if info["subfolder"] and target_name.startswith(info["subfolder"] + "_"):
                target_name = target_name[len(info["subfolder"]) + 1:]
            shutil.move(str(f), str(dest / target_name))
    shutil.rmtree(tmp_dir, ignore_errors=True)

    if not (dest / "model.bin").exists():
        raise RuntimeError("Download finished but model.bin is missing.")
    return dest


@dataclasses.dataclass
class WhisperModel:
    """
    Represents a whisper model or more specifically a model that can be used
    for transcriptions.
    """

    name: str
    path: Path


class WhisperModelManager:
    """
    Handles whisper models. Models can either be in the package directory or in
    given additional paths.

    Currently, it supports only to get a list of available models. In the
    future, it can be used to
    """

    def __init__(self, path_user_dir: Path | None = None):
        self.models: dict = {}
        self.path_user_dir = path_user_dir

        # Collect models in project directory. The bundled "models" package may
        # be absent (e.g. a small download that fetches models on first run),
        # so ignore it if it cannot be resolved.
        try:
            self._collect_whisper_models(impres.files(DIR_PACKAGE_MODELS))
        except (ModuleNotFoundError, FileNotFoundError, NotADirectoryError) as e:
            logger.warning("No bundled models package: %s", e)

        # Collect models in user directory.
        if path_user_dir is not None:
            self._collect_whisper_models(path_user_dir)

    def get_installed_models(self):
        return self.models

    def _collect_whisper_models(self, curpath: Path):
        if not curpath.is_dir():
            logger.warning("Given model path is not a directory: %s.", curpath)
            return

        for entry in curpath.iterdir():
            if not entry.is_dir():
                continue

            if entry.name in self.models:
                logger.warning(
                    "Found duplicate model name: %s (%s).",
                    entry.name,
                    entry.absolute(),
                )
                continue

            # Check here whether a `model.bin` file is present in
            # the directory. This is necessary for a whisper model.
            if not (entry / "model.bin").exists():
                logger.warning(
                    "Missing `model.bin` in model dir: %s. Ignoring.",
                    entry.absolute(),
                )
                continue

            self.models[entry.name] = WhisperModel(
                name=entry.name, path=entry.absolute()
            )
