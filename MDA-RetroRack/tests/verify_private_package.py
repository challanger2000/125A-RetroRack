"""Verify a private test ZIP against its staged bytes and independent QA identity.
Run on the build runner, before encryption. Never authorizes a release.
"""
import argparse
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import stat
import tempfile
import zipfile

BUNDLE = '125A MDA RetroRack.vst3'
MODULE = BUNDLE + '/Contents/x86_64-win/' + BUNDLE
INFO = BUNDLE + '/Contents/Resources/moduleinfo.json'
LOGO = BUNDLE + '/Contents/Resources/125A_Logo_Master_FINAL.svg'
LOGO_SHA = '54984ddaea38043e1449b2e5a8e80351ed73e66d922533814701b98b8fc3bc39'
NOTICES = 'DEPENDENCY-NOTICES/'
PIN = 'dabd5ad13cd869cba41046947fffc8e5ce5cd662'
ROOTS = {'BUILD.json', 'INDEPENDENT-QA.json', 'THIRD-PARTY-NOTICES.md',
         'USER-GUIDE.md', 'LICENSE-mda.txt', MODULE, INFO, NOTICES + 'NOTICE-MANIFEST.json'}


def need(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def verify(stage, archive, module_sha, commit, run):
    need(re.fullmatch(r'[0-9a-f]{64}', module_sha), 'Invalid expected module hash')
    need(re.fullmatch(r'[0-9a-f]{40}', commit), 'Invalid expected commit')
    need(re.fullmatch(r'[0-9]+', run), 'Invalid expected run')
    stage = Path(stage)
    files = {}
    for path in stage.rglob('*'):
        need(not path.is_symlink(), 'Unexpected staging symlink')
        if path.is_file():
            files[path.relative_to(stage).as_posix()] = path.read_bytes()
    need(ROOTS <= files.keys(), 'Missing package files')
    def obj(name):
        value = json.loads(files[name].decode('utf-8-sig'))
        need(isinstance(value, dict), 'Expected JSON object: ' + name)
        return value
    build, qa = obj('BUILD.json'), obj('INDEPENDENT-QA.json')
    need(build.get('commit') == commit and str(build.get('run')) == run and
         build.get('purpose') == 'PRIVATE_DAW_TEST_ONLY' and build.get('release_approved') is False,
         'Incorrect build identity or purpose')
    need(sha(files[MODULE]) == build.get('module_sha256') == qa.get('module_sha256') == module_sha,
         'Module hash does not match actual QA')
    need(qa.get('release_approved') is False and qa.get('tester_exit') == 0 and
         qa.get('validator_passed') == 47 and qa.get('validator_failed') == 0 and
         qa.get('positive_control') == qa.get('negative_control') == 'PASS' and
         qa.get('tester_commit') == '76cc9a941372345580c33de6785bb944184fec32' and
         qa.get('sdk_commit') == '3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96', 'Independent QA gate failed')
    need(qa.get('tester_status') == 'PASS' or
         (qa.get('tester_status') == 'WARNING' and qa.get('private_test_only') is True),
         'Non-approved independent status')
    obj(INFO)
    notices = obj(NOTICES + 'NOTICE-MANIFEST.json')
    need(notices.get('juce_commit') == PIN and all(notices.get(k) is False for k in
         ('entitlement_verified', 'complete_attribution_verified', 'release_approved')),
         'Notice provenance or authorization mismatch')
    entries = notices.get('files')
    need(isinstance(entries, dict) and len(entries) == 12, 'Expected twelve staged notices')
    allowed = set(ROOTS)
    for name, hashes in entries.items():
        name = NOTICES + name
        need(name in files and bool(files[name]), 'Missing notice: ' + name)
        data = files[name]
        blob = hashlib.sha1(('blob ' + str(len(data)) + '\0').encode('ascii') + data).hexdigest()
        need(hashes.get('sha256') == sha(data) and hashes.get('git_blob') == blob, 'Notice mismatch: ' + name)
        allowed.add(name)
    if LOGO in files:
        need(sha(files[LOGO]) == LOGO_SHA, 'Unexpected logo bytes')
        allowed.add(LOGO)
    need(set(files) == allowed, 'Unexpected staged file(s)')
    need(all(files[name] for name in files), 'Empty staged file')
    need(len({name.casefold() for name in files}) == len(files), 'Case-colliding staging files')
    with zipfile.ZipFile(archive) as z:
        seen = set()
        archived = set()
        for entry in z.infolist():
            name = entry.filename.rstrip('/')
            need(name and not name.startswith('/') and '\\' not in name and ':' not in name and
                 all(part not in ('', '.', '..') for part in name.split('/')), 'Unexpected ZIP path')
            need(name.casefold() not in seen, 'Duplicate ZIP path')
            seen.add(name.casefold())
            need(not stat.S_ISLNK(entry.external_attr >> 16), 'ZIP symlink')
            if entry.is_dir():
                need(any(PurePosixPath(name) in PurePosixPath(f).parents for f in files), 'Unexpected ZIP directory')
                continue
            need(name in files and entry.file_size == len(files[name]), 'Unexpected ZIP file or size: ' + name)
            need(z.read(entry) == files[name], 'ZIP bytes differ: ' + name)
            archived.add(name)
        need(archived == set(files), 'ZIP omitted staged files')
    return len(files)


def self_test():
    # Synthetic bytes only. No plugin is built or declared qualified here.
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp); stage = root / 'stage'; stage.mkdir()
        archive = root / 'build.zip'; commit = 'a' * 40; run = '123'; module = b'fixture, not a VST3'
        digest = sha(module)
        baseline = {name: b'fixture' for name in ROOTS}
        baseline.update({MODULE: module, INFO: b'{}', 'BUILD.json': json.dumps(dict(commit=commit, run=run,
            module_sha256=digest, purpose='PRIVATE_DAW_TEST_ONLY', release_approved=False)).encode(),
            'INDEPENDENT-QA.json': json.dumps(dict(module_sha256=digest, tester_exit=0, tester_status='WARNING',
            private_test_only=True, validator_passed=47, validator_failed=0, release_approved=False,
            positive_control='PASS', negative_control='PASS', tester_commit='76cc9a941372345580c33de6785bb944184fec32',
            sdk_commit='3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96')).encode()})
        records = {}
        for i in range(12):
            name = 'fixture' + str(i); data = name.encode(); baseline[NOTICES + name] = data
            records[name] = dict(sha256=sha(data), git_blob=hashlib.sha1(b'blob ' + str(len(data)).encode() + b'\0' + data).hexdigest())
        baseline[NOTICES + 'NOTICE-MANIFEST.json'] = json.dumps(dict(juce_commit=PIN, files=records,
            entitlement_verified=False, complete_attribution_verified=False, release_approved=False)).encode()
        def write(stage_files, zip_files):
            import shutil
            shutil.rmtree(stage); stage.mkdir()
            for name, data in stage_files.items():
                p = stage / name; p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(data)
            with zipfile.ZipFile(archive, 'w') as z:
                for name, data in zip_files.items(): z.writestr(name, data)
        def check(staged, zipped, valid):
            write(staged, zipped)
            try: verify(stage, archive, digest, commit, run)
            except (ValueError, KeyError, zipfile.BadZipFile):
                if valid: raise
            else: need(valid, 'Invalid package accepted')
        check(baseline, baseline, True)
        check(baseline, dict(baseline, **{MODULE: b'x'}), False)
        missing = dict(baseline); del missing[INFO]; check(baseline, missing, False)
        check(baseline, dict(baseline, **{'extra.txt': b'x'}), False)
        check(baseline, dict(baseline, **{'../outside': b'x'}), False)
        check(baseline, dict(baseline, **{MODULE.upper(): module}), False)
        for name, data in [(MODULE, b'wrong'), (NOTICES + 'fixture0', b'wrong'), ('extra.txt', b'wrong')]:
            changed = dict(baseline, **{name: data}); check(changed, changed, False)
        for field, value in [('tester_status', 'FAIL'), ('private_test_only', False), ('validator_failed', 1), ('release_approved', True)]:
            qa = json.loads(baseline['INDEPENDENT-QA.json']); qa[field] = value
            changed = dict(baseline, **{'INDEPENDENT-QA.json': json.dumps(qa).encode()}); check(changed, changed, False)
        print('PACKAGE_SELFTEST: 1 valid synthetic archive / 12 rejected fixtures PASS')


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--self-test', action='store_true')
    p.add_argument('stage', nargs='?'); p.add_argument('archive', nargs='?')
    p.add_argument('module_sha', nargs='?'); p.add_argument('commit', nargs='?'); p.add_argument('run', nargs='?')
    args = p.parse_args()
    if args.self_test: self_test()
    else:
        need(all((args.stage, args.archive, args.module_sha, args.commit, args.run)), 'Missing package verification inputs')
        count = verify(args.stage, args.archive, args.module_sha, args.commit, args.run)
        print(f'PACKAGE_VERIFIED: {count} staged files exact; private QA only; no release approval')
