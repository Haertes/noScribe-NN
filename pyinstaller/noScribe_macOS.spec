# -*- mode: python ; coding: utf-8 -*-
from PyInstaller.utils.hooks import collect_data_files
from PyInstaller.utils.hooks import collect_all

datas = [('../img/graphic_sw.png', 'img'), ('../img/noScribeLogo.ico', 'img'), ('../img/noScribeLogo.png', 'img'), ('../img/NNNoscribeLogo.ico', 'img'), ('../img/NNNoscribeLogo.png', 'img'), ('../LICENSE.txt', '.'), ('../models/precise', 'models/precise/'), ('../models/fast', 'models/fast/'), ('../prompts/prompt.yml', 'prompts'), ('../prompts/prompt_nd.yml', 'prompts/'), ('../pyannote', 'pyannote/'), ('../pyannote_legacy', 'pyannote_legacy/'), ('../README.md', '.'), ('../trans', 'trans/')]
binaries = []
hiddenimports = []
datas += collect_data_files('faster_whisper')
datas += collect_data_files('lightning_fabric')
tmp_ret = collect_all('pyannote')
datas += tmp_ret[0]; binaries += tmp_ret[1]; hiddenimports += tmp_ret[2]
tmp_ret = collect_all('speechbrain')
datas += tmp_ret[0]; binaries += tmp_ret[1]; hiddenimports += tmp_ret[2]
# huggingface_hub: needed to download the whisper models on first run (NN edition)
tmp_ret = collect_all('huggingface_hub')
datas += tmp_ret[0]; binaries += tmp_ret[1]; hiddenimports += tmp_ret[2]
hiddenimports += ['requests', 'certifi', 'urllib3', 'charset_normalizer', 'idna', 'filelock', 'tqdm']
# scipy's vendored array-API compat layer (used by pyannote/speechbrain for FFTs)
try:
    from PyInstaller.utils.hooks import collect_submodules as _cs
    hiddenimports += _cs('scipy._external.array_api_compat')
except Exception:
    pass
hiddenimports += ['scipy._external.array_api_compat.numpy.fft',
                  'scipy._external.array_api_compat.numpy']


a = Analysis(
    ['../noScribe/__main__.py'],
    pathex=['..'],
    binaries=binaries,
    datas=datas,
    hiddenimports=hiddenimports,
    hookspath=[],
    hooksconfig={},
    runtime_hooks=[],
    excludes=[],
    noarchive=False,
    optimize=0,
)
pyz = PYZ(a.pure)

exe = EXE(
    pyz,
    a.scripts,
    [],
    exclude_binaries=True,
    name='NNNoscribe',
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=True,
    console=False,
    disable_windowed_traceback=False,
    argv_emulation=False,
    target_arch=None,
    codesign_identity=None,
    entitlements_file=None,
    icon=['../img/NNNoscribeLogo.ico'],
)
coll = COLLECT(
    exe,
    a.binaries,
    a.datas,
    strip=False,
    upx=True,
    upx_exclude=[],
    name='NNNoscribe',
)
app = BUNDLE(
    coll,
    name='NNNoscribe.app',
    icon='../img/NNNoscribeLogo.ico',
    bundle_identifier='org.NNNoscribe.NNNoscribe',
    info_plist={"CFBundleShortVersionString":"0.7.1"},
)
