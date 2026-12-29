"""Check the preflight and archive contracts for new 0.18 Debug checkpoints."""

import importlib.util
from pathlib import Path
import sys
import tempfile


path = Path(__file__).resolve().parents[1] / 'debug_checkpoint.py'
spec = importlib.util.spec_from_file_location('debug_checkpoint', path)
check = importlib.util.module_from_spec(spec)
sys.dont_write_bytecode = True
spec.loader.exec_module(check)


def rejects(call):
    try:
        call()
    except ValueError:
        return
    raise AssertionError('Invalid checkpoint accepted')


def properties(name, code):
    return {'DEBUG_VERSION_NAME': name, 'DEBUG_VERSION_CODE': str(code)}


assert check.identity(properties('0.18.20', 298)) == ('0.18.20-debug', 298)
assert check.identity(properties('0.18.21', 299)) == ('0.18.21-debug', 299)
rejects(lambda: check.identity(properties('0.18.0', 298)))
rejects(lambda: check.identity(properties('0.18.20', 299)))
rejects(lambda: check.identity(properties('0.18.20-debug', 298)))

with tempfile.TemporaryDirectory() as temp:
    root = Path(temp)
    apk = root / 'EDuke32-0.18.20-debug-298.apk'
    notes = root / 'EDuke32-0.18.20-debug-298-changelog.md'
    tag = 'android-0.18.20-debug-298'
    badging = ("package: name='com.codex.eduke32.debug' versionCode='298' versionName='0.18.20-debug'\n"
               "application-label:'EDuke32 0.18.20 Debug'\n")
    notes.write_text('# EDuke32 0.18.20-debug (build 298)\n', encoding='utf-8')
    check.check_archive('0.18.20-debug', 298, tag, apk, notes, badging)
    rejects(lambda: check.check_archive('0.18.20-debug', 298, tag, apk, notes, badging.replace('20-debug', '0-debug')))
    rejects(lambda: check.check_archive('0.18.20-debug', 298, tag, apk, notes, badging.replace('20 Debug', '0 Debug')))
    rejects(lambda: check.check_archive('0.18.20-debug', 298, tag, apk.with_name('stale.apk'), notes, badging))
    rejects(lambda: check.check_archive('0.18.20-debug', 298, 'android-stale', apk, notes, badging))
    notes.write_text('# EDuke32 0.18.0-debug (build 298)\n', encoding='utf-8')
    rejects(lambda: check.check_archive('0.18.20-debug', 298, tag, apk, notes, badging))

print('Debug checkpoint preflight and archive identity checks passed')
