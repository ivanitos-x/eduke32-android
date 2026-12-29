"""Validate an Android 0.18 Debug checkpoint before building and before archiving."""

import argparse
from pathlib import Path
import re
import subprocess


def identity(properties):
    code = int(properties['DEBUG_VERSION_CODE'])
    version = properties['DEBUG_VERSION_NAME']
    if code < 298 or version != f'0.18.{code - 278}':
        raise ValueError(f'Invalid new 0.18 Debug checkpoint: {version}, code {code}')
    return version + '-debug', code


def check_archive(version, code, tag, apk, notes, badging):
    expected = f'EDuke32-{version}-{code}'
    if tag != f'android-{version}-{code}' or apk.name != expected + '.apk' or notes.name != expected + '-changelog.md':
        raise ValueError('Checkpoint tag, APK or changelog filename does not match the version')
    if notes.read_text(encoding='utf-8-sig').splitlines()[0] != f'# EDuke32 {version} (build {code})':
        raise ValueError('Checkpoint changelog heading does not match the version')
    package = next((line for line in badging.splitlines() if line.startswith('package: ')), '')
    fields = dict(re.findall(r"(\w+)='([^']*)'", package))
    if (fields.get('name'), fields.get('versionName'), fields.get('versionCode')) != ('com.codex.eduke32.debug', version, str(code)):
        raise ValueError('Packaged Android application ID or version does not match the checkpoint')
    if f"application-label:'EDuke32 {version.removesuffix('-debug')} Debug'" not in badging.splitlines():
        raise ValueError('Packaged launcher label does not match the checkpoint')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apk', type=Path)
    parser.add_argument('--changelog', type=Path)
    parser.add_argument('--tag')
    parser.add_argument('--aapt2', type=Path)
    args = parser.parse_args()
    android = Path(__file__).resolve().parent
    properties = dict(line.split('=', 1) for line in (android / 'version.properties').read_text().splitlines() if '=' in line)
    version, code = identity(properties)
    if any((args.apk, args.changelog, args.tag, args.aapt2)):
        if not all((args.apk, args.changelog, args.tag, args.aapt2)):
            parser.error('archive checking requires --apk, --changelog, --tag and --aapt2')
        badging = subprocess.check_output([str(args.aapt2.resolve()), 'dump', 'badging', str(args.apk)], encoding='utf-8')
        check_archive(version, code, args.tag, args.apk, args.changelog, badging)
        def commit(ref):
            return subprocess.check_output(['git', 'rev-parse', '--verify', ref], cwd=android, text=True).strip()
        if commit(f'refs/tags/{args.tag}^{{commit}}') != commit('HEAD'):
            raise ValueError('Checkpoint tag belongs to a different commit')
    print(f'Validated {version} (build {code})')


if __name__ == '__main__':
    main()
