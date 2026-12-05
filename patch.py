#!/usr/bin/env python3
"""Build the Z5 extension firmware from your own copy of Nikon's Z 5 C 1.50 update.

    python patch.py --source Z_5_0150.bin --output output/

No firmware is stored in this repository. The tool checks the SHA-256 of the file
you supply, decodes its MAIN module, verifies the original bytes of every edit,
applies them, and refuses to write anything unless the result matches the firmware hash
in the release manifest. Your input file is never changed and nothing is overwritten.

Decoding uses z5mod (https://github.com/youyli03/z5mod). It is downloaded once, at
a fixed commit with checked hashes, into third_party/. Use --z5mod to point at a
checkout you already have.

Python 3.10 or newer, standard library only.
"""
import argparse
import binascii
import hashlib
import importlib
import io
import json
import shutil
import struct
import sys
import tarfile
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
DATA = HERE / 'patch_data' / 'patches.json'
CARD_MODULE = HERE / 'card' / 'Z5APP.BIN'
THIRD_PARTY = HERE / 'third_party' / 'z5mod'
# Settings file: shutter sound on, type 1, volume 5, portrait display on (bit 27). Focal length, battery percent and
# portrait touch are on when their "off" bits (28, 29, 30) are clear.
MENU_DAT = struct.pack('<II', 0x4D53355A, 1 | (1 << 8) | (5 << 16) | (1 << 27))
RECORD_FILES = 20          # empty test-record files A:\Z5LOG\DIAG01.BIN .. DIAG20.BIN (the camera keeps only overwritten files)
RECORD_SIZE = 0x40000
# Stock MAIN alone, for going back to stock without re-flashing the EX sub-processor (see RESTORE_NOTE).
RESTORE_DIR = 'restore-stock-MAIN'
RESTORE_NOTE = """恢复原厂 MAIN（Restore stock MAIN） / English below

本文件夹的 EG165050.BIN 是尼康 Z 5 C 1.50 的原厂 MAIN 模块，从你自己的 Z_5_0150.bin 中原样取出，没有任何修改
（SHA-256 1d9742a951ea8a8ebe695fa9bb1f29a3be73e16dfe4a8372d997e903bbc58e98）。
刷入后相机的 MAIN 回到原厂 C 1.50。副处理器 EX 等其他部分不会被重新写入；本项目的固件从未改动过它们。

请用这个文件刷回原厂，不要用尼康官网的完整包 Z_5_0150.bin。
完整包除了 MAIN，还会重新写入副处理器 EX。如果这一段中途断电或取出电池，
相机可能完全无法开机，并且不能用软件修复。

步骤：
1. 电池充满。取下第三方镜头，装上尼康镜头或机身盖。
2. 只把本文件夹里的 EG165050.BIN 复制到存储卡（卡槽 1）根目录。
   卡上不要同时有本项目的 EG165050.BIN 或 Z_5_*.BIN。删除卡上的 Z5APP.BIN。
3. 设定菜单 → 固件版本 → 更新，按屏幕提示进行。
4. 更新过程中不要关机、不要取出电池或存储卡、不要按键。
   如果进度长时间不动，请继续等待，拍下屏幕，然后联系维护者，不要取出电池。

--------------------------------------------------------------------------------

EG165050.BIN in this folder is the stock MAIN module of the Nikon Z 5 C 1.50 firmware, taken unchanged from your own
Z_5_0150.bin (SHA-256 above). Installing it returns MAIN to stock C 1.50. The EX sub-processor and the other parts are
not written again; this project's firmware never changed them.

Use this file to go back to stock, not Nikon's full Z_5_0150.bin. The full package also re-flashes the EX
sub-processor; if power is lost or the battery is removed during that part, the camera may not turn on at all and
cannot be repaired by software.

Steps:
1. Charge the battery fully. Remove third-party lenses; fit a Nikon lens or the body cap.
2. Copy only EG165050.BIN from this folder to the root of the card in slot 1. Do not also keep this project's
   EG165050.BIN or a Z_5_*.BIN on the card. Delete Z5APP.BIN from the card.
3. Setup menu -> Firmware version -> Update, and follow the screen.
4. During the update do not turn the camera off, remove the battery or the card, or press buttons. If the progress
   stops for a long time, keep waiting, photograph the screen and contact the maintainer; do not remove the battery.
"""


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def fetch_z5mod(pin):
    """Download only the decoder files of z5mod at the pinned commit."""
    url = 'https://codeload.github.com/youyli03/z5mod/tar.gz/' + pin['commit']
    print('Downloading the z5mod decoder at commit %s ...' % pin['commit'][:7])
    with urllib.request.urlopen(url, timeout=120) as response:
        blob = response.read()
    wanted = pin['files']
    found = {}
    with tarfile.open(fileobj=io.BytesIO(blob), mode='r:gz') as tar:
        for member in tar.getmembers():
            relative = member.name.split('/', 1)[-1]
            if relative in wanted and member.isfile():
                found[relative] = tar.extractfile(member).read()
    if set(found) != set(wanted):
        raise SystemExit('z5mod download is missing: %s' % sorted(set(wanted) - set(found)))
    for relative, data in found.items():
        if sha256(data) != wanted[relative]:
            raise SystemExit('z5mod file hash differs: %s' % relative)
    for relative, data in found.items():
        target = THIRD_PARTY / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)


def load_decoder(args, pin):
    if args.z5mod:
        source = Path(args.z5mod) / 'firmware' / 'src'
    else:
        source = THIRD_PARTY / 'firmware' / 'src'
        missing = [f for f in pin['files'] if not (THIRD_PARTY / f).exists()]
        if missing:
            fetch_z5mod(pin)
    if not (source / 'z5mod_fw' / 'container.py').exists():
        raise SystemExit('z5mod decoder not found under %s' % source)
    sys.path.insert(0, str(source))
    return importlib.import_module('z5mod_fw.container')


def apply_patches(module, data):
    """Check every original byte, apply the edits and appends, reseal the CRC."""
    if sha256(module) != data['stock_main_sha256']:
        raise SystemExit('The MAIN module is not the expected Z 5 C 1.50 module; nothing was written.')
    if binascii.crc_hqx(module, 0):
        raise SystemExit('The MAIN module CRC is not valid; nothing was written.')
    body = bytearray(module[:-2])
    edits = sorted(data['edits'], key=lambda e: int(e['offset'], 16))
    position = 0
    for edit in edits:
        offset = int(edit['offset'], 16)
        expected, replacement = bytes.fromhex(edit['expected']), bytes.fromhex(edit['replacement'])
        if offset < position or len(expected) != len(replacement) or offset + len(expected) > len(body):
            raise SystemExit('Patch data is inconsistent at %s.' % edit['name'])
        if body[offset:offset + len(expected)] != expected:
            raise SystemExit('Original bytes differ at %s; nothing was written.' % edit['name'])
        position = offset + len(expected)
    for append in data['appends']:
        align = append['align']
        start = (len(body) + align - 1) & ~(align - 1)
        body += bytes(start - len(body)) + bytes.fromhex(append['data'])
    for edit in edits:
        offset = int(edit['offset'], 16)
        replacement = bytes.fromhex(edit['replacement'])
        body[offset:offset + len(replacement)] = replacement
    body += binascii.crc_hqx(body, 0).to_bytes(2, 'big')
    if binascii.crc_hqx(body, 0):
        raise SystemExit('Internal error: the new CRC does not verify; nothing was written.')
    return bytes(body)


def write_new(path, data):
    if path.exists():
        raise SystemExit('%s already exists; choose a new --output folder.' % path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def main():
    parser = argparse.ArgumentParser(description='Build the Z5 extension firmware from your own Z_5_0150.bin.')
    parser.add_argument('--source', required=True, type=Path, help='Nikon Z 5 C 1.50 update file (Z_5_0150.bin)')
    parser.add_argument('--output', default=Path('output'), type=Path, help='new or empty folder for the results')
    parser.add_argument('--z5mod', help='use this z5mod checkout instead of downloading')
    args = parser.parse_args()

    data = json.loads(DATA.read_text(encoding='utf-8'))
    raw = args.source.read_bytes()
    if sha256(raw) != data['stock_package_sha256']:
        raise SystemExit('This is not the Nikon Z 5 C 1.50 update file (SHA-256 differs); nothing was written.')
    container = load_decoder(args, data['z5mod'])
    _, modules = container.load(args.source)
    main_module = container.main_module(modules)
    output = apply_patches(main_module.data, data)
    if sha256(output) != data['output_sha256']:
        raise SystemExit('The result does not match the release manifest; nothing was written.')
    card = CARD_MODULE.read_bytes()
    if sha256(card) != data['card_module_sha256']:
        raise SystemExit('card/Z5APP.BIN does not match the release manifest; nothing was written.')
    stock = bytes(main_module.data)
    if sha256(stock) != data['stock_main_sha256'] or binascii.crc_hqx(stock, 0):
        raise SystemExit('The stock MAIN module does not verify; nothing was written.')

    write_new(args.output / RESTORE_DIR / 'EG165050.BIN', stock)
    write_new(args.output / RESTORE_DIR / 'README.txt', RESTORE_NOTE.replace('\n', '\r\n').encode('utf-8-sig'))
    write_new(args.output / 'EG165050.BIN', output)
    write_new(args.output / 'card' / 'Z5APP.BIN', card)
    write_new(args.output / 'card' / 'SHUTTER' / 'MENU.DAT', MENU_DAT)
    for name, digest in data['card_sounds'].items():
        sound = (HERE / 'card' / 'SHUTTER' / name).read_bytes()
        if sha256(sound) != digest:
            raise SystemExit('card/SHUTTER/%s does not match the tested file.' % name)
        write_new(args.output / 'card' / 'SHUTTER' / name, sound)
    for i in range(1, RECORD_FILES + 1):
        write_new(args.output / 'card' / 'Z5LOG' / ('DIAG%02d.BIN' % i), bytes(RECORD_SIZE))
    print('Built %s' % (args.output / 'EG165050.BIN'))
    print('  SHA-256 %s' % data['output_sha256'])
    print('Card files are in %s' % (args.output / 'card'))
    print('Five test sounds and 20 empty test-record files (Z5LOG) are included. See README.md before flashing.')
    print('Stock MAIN for going back to stock: %s (use it instead of the full Z_5_0150.bin)'
          % (args.output / RESTORE_DIR / 'EG165050.BIN'))


if __name__ == '__main__':
    main()
