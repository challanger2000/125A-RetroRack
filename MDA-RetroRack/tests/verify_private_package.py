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
from dependency_notice_pins import JUCE_PIN as PIN, EXPECTED_NOTICE_BLOBS

BUNDLE = '125A MDA RetroRack.vst3'
MODULE = BUNDLE + '/Contents/x86_64-win/' + BUNDLE
INFO = BUNDLE + '/Contents/Resources/moduleinfo.json'
LOGO = BUNDLE + '/Contents/Resources/125A_Logo_Master_FINAL.svg'
LOGO_SHA = '54984ddaea38043e1449b2e5a8e80351ed73e66d922533814701b98b8fc3bc39'
NOTICES = 'DEPENDENCY-NOTICES/'
ROOTS = {'BUILD.json', 'INDEPENDENT-QA.json', 'THIRD-PARTY-NOTICES.md',
         'USER-GUIDE.md', 'LICENSE-mda.txt', MODULE, INFO, NOTICES + 'NOTICE-MANIFEST.json'}


def need(ok, message):
    if not ok:
        raise ValueError(message)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def parse_json(source):
    # Reject ambiguous metadata rather than relying on a JSON reader's
    # first-key/last-key policy. Applies recursively to all manifest objects.
    def unique(pairs):
        result = {}
        for k, v in pairs:
            need(k not in result, 'Duplicate JSON key: ' + k)
            result[k] = v
        return result
    def reject_constant(value):
        raise ValueError('Non-JSON numeric constant: ' + value)
    return json.loads(source, object_pairs_hook=unique, parse_constant=reject_constant)


def parse_moduleinfo(data):
    # The pinned Steinberg generator is JSON5Writer, which emits trailing
    # commas. Accept only that extension; preserve all quoted string bytes.
    source = data.decode('utf-8-sig')
    parts = []
    last = ''
    i = 0
    while i < len(source):
        ch = source[i]
        if ch == '"':
            end = i + 1
            while end < len(source):
                if source[end] == '\\':
                    end += 2
                    continue
                if source[end] == '"':
                    break
                end += 1
            need(end < len(source), 'Unterminated moduleinfo string')
            parts.append(source[i:end+1]); last = '"'; i = end+1
            continue
        if ch == ',':
            j = i + 1
            while j < len(source) and source[j] in ' \t\r\n':
                j += 1
            if j < len(source) and source[j] in '}]':
                need(last and last not in '[{,:', 'Invalid moduleinfo comma')
                i += 1; last = ','; continue
        parts.append(ch)
        if ch not in ' \t\r\n': last = ch
        i += 1
    info = parse_json(''.join(parts))
    need(isinstance(info, dict) and info.get('Name') == BUNDLE[:-5] and
         info.get('Version') == '0.1.0', 'Incorrect moduleinfo identity')
    factory, classes = info.get('Factory Info'), info.get('Classes')
    need(isinstance(factory, dict) and factory.get('Vendor') == '125A Systems' and
         isinstance(classes, list) and all(isinstance(c, dict) for c in classes),
         'Incorrect moduleinfo factory/classes')
    cids = [c.get('CID') for c in classes]
    need(all(isinstance(cid, str) and re.fullmatch(r'[0-9A-Fa-f]{32}', cid) for cid in cids) and
         len({cid.lower() for cid in cids}) == len(cids), 'Invalid moduleinfo class ID')
    categories = [c.get('Category') for c in classes]
    need(categories.count('Audio Module Class') == 1 and categories.count('Component Controller Class') == 1,
         'Missing or duplicate component/controller class')
    return info


def verify(stage, archive, module_sha, commit, run):
    return _verify(stage, archive, module_sha, commit, run, EXPECTED_NOTICE_BLOBS)


def _verify(stage, archive, module_sha, commit, run, expected_notice_blobs):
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
        value = parse_json(files[name].decode('utf-8-sig'))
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
    parse_moduleinfo(files[INFO])
    notices = obj(NOTICES + 'NOTICE-MANIFEST.json')
    need(notices.get('juce_commit') == PIN and all(notices.get(k) is False for k in
         ('entitlement_verified', 'complete_attribution_verified', 'release_approved')),
         'Notice provenance or authorization mismatch')
    entries = notices.get('files')
    need(isinstance(entries, dict) and set(entries) == set(expected_notice_blobs),
         'Incorrect pinned notice paths')
    allowed = set(ROOTS)
    for name, hashes in entries.items():
        expected_blob = expected_notice_blobs[name]
        name = NOTICES + name
        need(name in files and bool(files[name]), 'Missing notice: ' + name)
        data = files[name]
        blob = hashlib.sha1(('blob ' + str(len(data)) + '\0').encode('ascii') + data).hexdigest()
        need(isinstance(hashes, dict) and hashes.get('sha256') == sha(data)
             and hashes.get('git_blob') == blob == expected_blob, 'Notice mismatch: ' + name)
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
        moduleinfo = dict(Name=BUNDLE[:-5], Version='0.1.0', **{'Factory Info': {'Vendor': '125A Systems'},
            'Classes': [{'CID': 'a'*32, 'Category': 'Audio Module Class', 'Name': 'quoted, } \" string'},
                        {'CID': 'b'*32, 'Category': 'Component Controller Class'}]})
        strict_info = json.dumps(moduleinfo).encode()
        # Generate the same JSON5 trailing commas as the pinned SDK writer.
        trailing_info = b'{"Name":"125A MDA RetroRack","Version":"0.1.0","Factory Info":{"Vendor":"125A Systems",},"Classes":[{"CID":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","Category":"Audio Module Class","Name":"quoted, } \\\" string",},{"CID":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb","Category":"Component Controller Class",},],}'
        need(parse_moduleinfo(strict_info) == parse_moduleinfo(trailing_info), 'JSON5 string bytes changed')
        baseline.update({MODULE: module, INFO: trailing_info, 'BUILD.json': json.dumps(dict(commit=commit, run=run,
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
        fixture_pins = {name: hashes['git_blob'] for name, hashes in records.items()}
        def write(stage_files, zip_files):
            import shutil
            shutil.rmtree(stage); stage.mkdir()
            for name, data in stage_files.items():
                p = stage / name; p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(data)
            with zipfile.ZipFile(archive, 'w') as z:
                for name, data in zip_files.items(): z.writestr(name, data)
        def check(staged, zipped, valid):
            write(staged, zipped)
            try: _verify(stage, archive, digest, commit, run, fixture_pins)
            except (ValueError, KeyError, zipfile.BadZipFile):
                if valid: raise
            else: need(valid, 'Invalid package accepted')
        check(baseline, baseline, True)
        # The public production entry point must reject a self-consistent
        # synthetic inventory, even though its count and all hashes agree.
        try: verify(stage, archive, digest, commit, run)
        except ValueError as e: need(str(e) == 'Incorrect pinned notice paths', 'Wrong rejection reason')
        else: raise ValueError('Production verifier accepted synthetic notice paths')
        # Correct production paths with fabricated but self-consistent hashes
        # must also fail the public verifier (not merely the fixture helper).
        changed = dict(baseline)
        manifest = json.loads(changed[NOTICES + 'NOTICE-MANIFEST.json'])
        manifest['files'] = {}
        for old in records:
            del changed[NOTICES + old]
        for name in EXPECTED_NOTICE_BLOBS:
            data = name.encode('utf-8')
            changed[NOTICES + name] = data
            manifest['files'][name] = dict(sha256=sha(data), git_blob=hashlib.sha1(b'blob ' + str(len(data)).encode() + b'\0' + data).hexdigest())
        changed[NOTICES + 'NOTICE-MANIFEST.json'] = json.dumps(manifest).encode()
        write(changed, changed)
        try: verify(stage, archive, digest, commit, run)
        except ValueError as e: need(str(e).startswith('Notice mismatch: '), 'Wrong rejection reason')
        else: raise ValueError('Production verifier accepted fabricated notice bytes')
        # Same count, internally coherent replacement path and/or contents.
        for rename in (False, True):
            changed = dict(baseline)
            manifest = json.loads(changed[NOTICES + 'NOTICE-MANIFEST.json'])
            old = 'fixture0'; name = 'replacement' if rename else old
            data = b'changed notice'; del changed[NOTICES + old]
            changed[NOTICES + name] = data
            del manifest['files'][old]
            manifest['files'][name] = dict(sha256=sha(data), git_blob=hashlib.sha1(b'blob ' + str(len(data)).encode() + b'\0' + data).hexdigest())
            changed[NOTICES + 'NOTICE-MANIFEST.json'] = json.dumps(manifest).encode()
            check(changed, changed, False)
        strict = dict(baseline, **{INFO: strict_info}); check(strict, strict, True)
        for data in (b'{"Name":,}', b'{,}', trailing_info.replace(b'"Classes":[', b'"Classes":[,'),
                     trailing_info.replace(b'"Version":"0.1.0"', b'"Version":"9.9.9"'),
                     trailing_info.replace(b'"CID":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"', b'"CID":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"'),
                     trailing_info.replace(b'"Version":', b'"Version":"0.1.0","Version":'),
                     trailing_info.replace(b'"Component Controller Class"', b'"Other"')):
            changed = dict(baseline, **{INFO: data}); check(changed, changed, False)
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
        # Staging and ZIP bytes are identical in these negative cases; only
        # contradictory metadata makes the package invalid.
        for name, duplicate in (
            ('BUILD.json', b'"release_approved":true,'),
            ('INDEPENDENT-QA.json', b'"tester_status":"FAIL",'),
            (NOTICES + 'NOTICE-MANIFEST.json', b'"entitlement_verified":true,'),
            ('INDEPENDENT-QA.json', b'"tester_exit":NaN,'),
        ):
            changed = dict(baseline, **{name: b'{' + duplicate + baseline[name][1:]})
            check(changed, changed, False)
        # Also challenge nested object metadata, not just root keys.
        name = NOTICES + 'NOTICE-MANIFEST.json'
        data = baseline[name].replace(b'"sha256":', b'"sha256":"wrong","sha256":', 1)
        need(data != baseline[name], 'Nested fixture did not change')
        changed = dict(baseline, **{name: data}); check(changed, changed, False)
        print('PACKAGE_SELFTEST: 2 valid synthetic archives / 28 rejected fixtures PASS')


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
