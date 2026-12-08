"""Stage a clean V1.0 audience-facing ZIP from a runner-verified private ZIP.

This is local packaging only, not public distribution authorization.
Usage: python tools/package_public.py INPUT.zip OUTPUT.zip EXPECTED_ZIP_SHA256 EXPECTED_MODULE_SHA256
Supply the digests from the actual completed V1.0 workflow.
"""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import stat
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tests'))
from verify_private_package import (BUNDLE, MODULE, INFO, LOGO, LOGO_SHA,
    NOTICES, parse_moduleinfo, class_identity, parse_json, need)
from dependency_notice_pins import EXPECTED_NOTICE_BLOBS, JUCE_PIN

def digest(data):
    return hashlib.sha256(data).hexdigest()

def stage(source, destination, archive_sha, module_sha):
    need(not destination.exists(), 'Refusing to overwrite an existing archive')
    need(digest(source.read_bytes()) == archive_sha.lower(), 'Input archive hash mismatch')
    with zipfile.ZipFile(source) as z:
        seen = set()
        files = {}
        for entry in z.infolist():
            name = entry.filename.rstrip('/')
            need(name and not name.startswith('/') and '\\' not in name and ':' not in name
                 and all(p not in ('', '.', '..') for p in name.split('/')), 'Unsafe ZIP path')
            need(name.casefold() not in seen and not stat.S_ISLNK(entry.external_attr >> 16),
                 'Duplicate path or symlink')
            seen.add(name.casefold())
            if not entry.is_dir():
                files[name] = z.read(entry)
    build = parse_json(files['BUILD.json'].decode('utf-8-sig'))
    qa = parse_json(files['INDEPENDENT-QA.json'].decode('utf-8-sig'))
    factory = parse_json(files['FACTORY-CLASSES.json'].decode('utf-8-sig'))
    need(digest(files[MODULE]) == build['module_sha256'] == qa['module_sha256']
         == factory['module_sha256'] == module_sha.lower(), 'Module/QA hash mismatch')
    need(build.get('purpose') == 'PRIVATE_DAW_TEST_ONLY' and qa['tester_exit'] == 0
         and qa['validator_passed'] == 47 and qa['validator_failed'] == 0
         and qa['positive_control'] == qa['negative_control'] == 'PASS',
         'Independent qualification evidence missing')
    parse_moduleinfo(files[INFO], factory['classes']) # strict V1.0 version check
    need(class_identity(factory['classes']) == {
        'Audio Module Class': 'ABCDEF019182FAEB413132354D64526B',
        'Component Controller Class': 'ABCDEF011234ABCD413132354D64526B'},
        'Unexpected plugin identity')
    need(digest(files[LOGO]) == LOGO_SHA, 'Logo hash mismatch')
    notice = parse_json(files[NOTICES + 'NOTICE-MANIFEST.json'].decode('utf-8-sig'))
    need(notice['juce_commit'] == JUCE_PIN and set(notice['files']) == set(EXPECTED_NOTICE_BLOBS),
         'Incorrect dependency notice inventory')
    output = {p: files[p] for p in (MODULE, INFO, LOGO, 'LICENSE-mda.txt')}
    for name, blob in EXPECTED_NOTICE_BLOBS.items():
        data = files[NOTICES + name]
        git_blob = hashlib.sha1(('blob ' + str(len(data)) + '\0').encode('ascii') + data).hexdigest()
        need(data and git_blob == blob == notice['files'][name]['git_blob']
             and digest(data) == notice['files'][name]['sha256'], 'Notice hash mismatch: ' + name)
        output[NOTICES + name] = data
    output['README.md'] = (ROOT / 'docs/PUBLIC-README.md').read_bytes()
    output['THIRD-PARTY-NOTICES.md'] = (ROOT / 'docs/PUBLIC-NOTICES.md').read_bytes()
    output['LICENSE-mda-mirror.txt'] = (ROOT / 'docs/MIRROR-LICENSE.txt').read_bytes()
    output['SHA256SUMS.txt'] = ''.join(digest(data) + '  ' + name + '\n'
                                        for name, data in sorted(output.items())).encode('utf-8')
    try:
        with zipfile.ZipFile(destination, 'x', compression=zipfile.ZIP_DEFLATED,
                             compresslevel=9) as z:
            for name, data in sorted(output.items()):
                z.writestr(name, data)
        with zipfile.ZipFile(destination) as z:
            need(z.testzip() is None and set(z.namelist()) == set(output)
                 and all(z.read(name) == data for name, data in output.items()),
                 'Public ZIP verification failed')
    except BaseException:
        destination.unlink(missing_ok=True)
        raise
    print('Audience-facing staging ZIP:', destination)
    print('SHA256:', digest(destination.read_bytes()))
    print('Public distribution approval is separate from this packaging check.')

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('destination', type=Path)
    p.add_argument('archive_sha')
    p.add_argument('module_sha')
    a = p.parse_args()
    stage(a.source, a.destination, a.archive_sha, a.module_sha)
