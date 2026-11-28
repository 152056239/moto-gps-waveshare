#!/usr/bin/env python3
"""Check an exported source ZIP in an isolated temporary directory (macOS tools)."""
import argparse
from pathlib import Path
import subprocess
import tempfile
import zipfile

from verify_share import verify


def run(*args, cwd):
    result = subprocess.run(args, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if result.returncode:
        print(result.stdout)
        raise SystemExit(result.returncode)
    print('PASS:', ' '.join(str(a) for a in args[:3]))
    print('\n'.join(result.stdout.splitlines()[-4:]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('archive', type=Path)
    args = parser.parse_args()
    verify(args.archive)
    with tempfile.TemporaryDirectory(prefix='moto-share-smoke-') as directory:
        work = Path(directory)
        with zipfile.ZipFile(args.archive) as archive:
            archive.extractall(work)
            root = work / archive.namelist()[0].split('/')[0]
        run('python3', 'scripts/replica/test_configuration.py', cwd=root)
        run('swift', 'test', '--package-path', 'platforms/ios', cwd=root)
        run('cmake', '-S', 'tests/native', '-B', 'build-smoke', cwd=root)
        run('cmake', '--build', 'build-smoke', '-j', '4', cwd=root)
        run('ctest', '--test-dir', 'build-smoke', '--output-on-failure', cwd=root)
    print('Exported source smoke checks passed; temporary checkout cleaned up.')


if __name__ == '__main__':
    main()
