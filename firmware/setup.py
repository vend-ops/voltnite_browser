"""Populate only pinned third-party sources. Run before make or idf.py."""
import hashlib
import shutil
import sys
import tarfile
import tempfile
import urllib.request
from pathlib import Path

root = Path(__file__).resolve().parent / 'components'


def unpack(name, url, checksum, prefix, keep):
    with tempfile.TemporaryDirectory() as temp:
        archive = Path(temp)/name
        if len(sys.argv) > 1:
            archive = Path(sys.argv[1])/name
        else:
            urllib.request.urlretrieve(url, archive)
        if hashlib.sha256(archive.read_bytes()).hexdigest() != checksum:
            raise RuntimeError(f'Unexpected {name} checksum')
        with tarfile.open(archive) as tar:
            for entry in tar:
                if not entry.isfile() or not entry.name.startswith(prefix):
                    continue
                rel = Path(entry.name[len(prefix):])
                if rel.is_absolute() or '..' in rel.parts or str(rel.parts[0]) not in keep:
                    continue
                folder = root/('lvgl' if name == 'lv.tar.gz' else 'duktape')
                dest = folder/(rel if name == 'lv.tar.gz' else rel.name)
                dest.parent.mkdir(parents=True, exist_ok=True)
                with tar.extractfile(entry) as src, dest.open('wb') as dst:
                    shutil.copyfileobj(src, dst)


unpack('lv.tar.gz', 'https://codeload.github.com/lvgl/lvgl/tar.gz/refs/tags/v9.2.2',
       '129b4e00e06639fa79d7e8a6cab3c1ecce2445b1a246652ccd34f22e7b17ad6f',
       'lvgl-9.2.2/', {'src', 'lvgl.h', 'lv_version.h', 'LICENCE.txt'})
unpack('duk.tar.xz', 'https://duktape.org/duktape-2.7.0.tar.xz',
       '90f8d2fa8b5567c6899830ddef2c03f3c27960b11aca222fa17aa7ac613c2890',
       'duktape-2.7.0/', {'src', 'LICENSE.txt'})
cfg = root/'duktape/duk_config.h'
cfg.write_text(cfg.read_text().replace('#undef DUK_USE_INTERRUPT_COUNTER',
    '#define DUK_USE_INTERRUPT_COUNTER').replace('#undef DUK_USE_EXEC_TIMEOUT_CHECK',
    'extern int js_timeout(void *);\n#define DUK_USE_EXEC_TIMEOUT_CHECK(u) js_timeout(u)'))
