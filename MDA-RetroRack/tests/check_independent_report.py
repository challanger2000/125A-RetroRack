"""Check consistency of the pinned 125A Tester evidence before accepting QA.
This verifies reports, not the plugin's behavior or independent audit coverage.
"""
from collections import Counter
from pathlib import Path
import json
import re
import sys

PREFIX = re.compile(r'^\[(PASS|WARN|FAIL|INFO)\] .+$')
VALIDATOR = re.compile(r'^Result: (\d+) tests passed, (\d+) tests failed$')
RELEASE = {'PASS': 'PASS', 'WARNING': 'REVIEW WARNINGS', 'FAIL': 'NOT RECOMMENDED'}


def need(ok, message):
    if not ok:
        raise ValueError(message)


def strict_json(raw):
    def unique(pairs):
        result = {}
        for key, value in pairs:
            need(key not in result, 'duplicate JSON key: ' + key)
            result[key] = value
        return result
    def reject(value):
        raise ValueError('invalid JSON numeric constant: ' + value)
    return json.loads(raw, object_pairs_hook=unique, parse_constant=reject)


def verify(raw, qa, validator, plugin, exit_code, label):
    data = strict_json(raw)
    need(type(data) is dict, 'expected report object')
    need(type(data.get('schemaVersion')) is int and data['schemaVersion'] == 1
         and data.get('testerVersion') == '0.3.3', 'report schema/version mismatch')
    need(data.get('pluginPath') == plugin and isinstance(data.get('pluginId'), str)
         and re.fullmatch(r'[0-9a-f]{16}', data['pluginId']), 'report identity mismatch')
    need(type(data.get('exitCode')) is int and data['exitCode'] == exit_code,
         'report exit mismatch')
    lines = qa.splitlines()
    need([line for line in lines if line.startswith('Plugin: ')] == ['Plugin: ' + plugin],
         'text report identity mismatch')
    findings = [line for line in lines if PREFIX.fullmatch(line)]
    need(findings and data.get('findings') == findings, 'JSON/text findings mismatch')
    counts = Counter(PREFIX.fullmatch(line)[1] for line in findings)
    measured = {'pass': counts['PASS'], 'warning': counts['WARN'], 'fail': counts['FAIL']}
    reported = data.get('counts')
    need(type(reported) is dict and reported.keys() == measured.keys()
         and all(type(value) is int for value in reported.values())
         and reported == measured and measured['pass'] > 0, 'finding count mismatch')
    summary = [line for line in lines if line.startswith('RESULT:')]
    need(summary == ['RESULT: {pass} PASS / {warning} WARNING / {fail} FAIL'.format(**measured)],
         'text summary mismatch')
    status = 'FAIL' if measured['fail'] else 'WARNING' if measured['warning'] else 'PASS'
    need(data.get('status') == status and exit_code == (1 if status == 'FAIL' else 0),
         'report status contradicts findings or process exit')
    need([line for line in lines if line.startswith('RELEASE:')]
         == ['RELEASE: ' + RELEASE[status]], 'missing or inconsistent final verdict')
    summaries = [line.strip() for line in validator.splitlines() if line.strip().startswith('Result:')]
    need(len(summaries) == 1 and VALIDATOR.fullmatch(summaries[0]), 'missing/ambiguous validator summary')
    if label == 'negative-control':
        need(status == 'FAIL' and any(line.startswith('[FAIL] Audio Silence process (32-bit) - ')
                                      for line in findings), 'negative control did not detect silence fault')
    else:
        need(label in ('positive-control', 'MDA'), 'unknown report label')
        if label == 'positive-control':
            need(status == 'PASS', 'positive control not PASS')
        if status != 'FAIL':
            # Required checks cannot silently disappear from an otherwise consistent report.
            required = ['Module load', 'Component creation', 'Component initialize',
                        '32-bit sample processing', 'Component state roundtrip',
                        'Audio Silence process (32-bit)', 'Audio Impulse process (32-bit)',
                        'Audio DC process (32-bit)', 'Audio Denormal process (32-bit)',
                        'Lifecycle stress (32-bit)', 'Offline processing (32-bit)',
                        'Fresh-process audio matrix', 'Reload/instantiation stress',
                        'Fresh-instance state verification', 'Steinberg VST3 validator']
            if label == 'MDA':
                required += ['Parameter metadata', 'Parameter string conversion summary',
                             'Parameter automation stress (32-bit)', 'Bypass processing stress (32-bit)',
                             'Editor lifecycle / GUI runtime']
            else:
                required += ['64-bit sample processing', 'Audio Silence process (64-bit)']
            for title in required:
                need(any(line.startswith('[PASS] ' + title + ' - ') for line in findings),
                     'missing required PASS: ' + title)
            need(summaries == ['Result: 47 tests passed, 0 tests failed'],
                 'pinned validator result mismatch')
    return data


def self_test():
    from copy import deepcopy
    # Synthetic reports model the documented pinned schema. Not native QA evidence.
    plugin = r'C:\fixture\MDA.vst3'
    common = ['Module load', 'Component creation', 'Component initialize',
              '32-bit sample processing', 'Component state roundtrip',
              'Audio Silence process (32-bit)', 'Audio Impulse process (32-bit)',
              'Audio DC process (32-bit)', 'Audio Denormal process (32-bit)',
              'Lifecycle stress (32-bit)', 'Offline processing (32-bit)',
              'Fresh-process audio matrix', 'Reload/instantiation stress',
              'Fresh-instance state verification', 'Steinberg VST3 validator']
    def fixture(label):
        names = common + (['64-bit sample processing', 'Audio Silence process (64-bit)'] if label == 'positive-control' else
                         ['Parameter metadata', 'Parameter string conversion summary',
                          'Parameter automation stress (32-bit)', 'Bypass processing stress (32-bit)',
                          'Editor lifecycle / GUI runtime'])
        findings = ['[PASS] ' + name + ' - fixture' for name in names]
        if label == 'MDA':
            findings += ['[WARN] unsupported rate - fixture']
        if label == 'negative-control':
            findings[5] = '[FAIL] Audio Silence process (32-bit) - fixture'
        d = {'schemaVersion': 1, 'testerVersion': '0.3.3', 'pluginPath': plugin,
             'pluginId': '0123456789abcdef', 'findings': findings}
        return coherent(d)
    def coherent(d):
        d['counts'] = {name: sum(line.startswith('[' + tag + '] ') for line in d['findings'])
                       for name, tag in [('pass', 'PASS'), ('warning', 'WARN'), ('fail', 'FAIL')]}
        d['status'] = 'FAIL' if d['counts']['fail'] else 'WARNING' if d['counts']['warning'] else 'PASS'
        d['exitCode'] = int(d['status'] == 'FAIL')
        return d
    def txt(d):
        return '\n'.join(['Plugin: ' + plugin, *d['findings'],
                          'RESULT: {pass} PASS / {warning} WARNING / {fail} FAIL'.format(**d['counts']),
                          'RELEASE: ' + RELEASE[d['status']]]) + '\n'
    val = 'Result: 47 tests passed, 0 tests failed\n'
    positives = 0
    for label in ('positive-control', 'negative-control', 'MDA'):
        d = fixture(label)
        verify(json.dumps(d), txt(d), val, plugin, d['exitCode'], label)
        positives += 1
    baseline = fixture('positive-control')
    raw, qa = json.dumps(baseline), txt(baseline)
    negatives = []
    def change(field, value):
        d = deepcopy(baseline); d[field] = value
        return json.dumps(d)
    negatives += [(change('counts', {'pass': 0, 'warning': 0, 'fail': 0}), qa, val, 0),
                  (change('status', 'WARNING'), qa, val, 0),
                  (change('exitCode', 1), qa, val, 0),
                  (change('testerVersion', '0.0.0'), qa, val, 0),
                  (change('schemaVersion', True), qa, val, 0),
                  (change('pluginPath', 'other'), qa, val, 0),
                  (change('findings', []), qa, val, 0),
                  ('{"status":"FAIL",' + raw[1:], qa, val, 0),
                  (raw, qa.replace('RELEASE: PASS', ''), val, 0),
                  (raw, qa.replace('RESULT:', 'OMITTED:'), val, 0),
                  (raw, qa + 'RESULT: 0 PASS / 0 WARNING / 0 FAIL\n', val, 0),
                  (raw, qa.replace(plugin, 'other'), val, 0),
                  (raw, qa, val + val, 0), (raw, qa, 'Result: 1 tests passed, 0 tests failed\n', 0),
                  (raw, qa, val, 1)]
    missing = deepcopy(baseline); missing['findings'].pop(5); coherent(missing)
    negatives.append((json.dumps(missing), txt(missing), val, 0))
    for i, args in enumerate(negatives):
        try:
            verify(args[0], args[1], args[2], plugin, args[3], 'positive-control')
        except ValueError:
            continue
        raise RuntimeError(f'negative fixture {i} accepted')
    print(f'INDEPENDENT_REPORT_SELFTEST: {positives} positive / {len(negatives)} rejected synthetic reports PASS')


if __name__ == '__main__':
    if sys.argv[1:] == ['--self-test']:
        self_test()
    else:
        need(len(sys.argv) == 7, 'usage: check_independent_report.py JSON TXT VALIDATOR PLUGIN EXIT LABEL')
        verify(*(Path(p).read_text(encoding='utf-8-sig') for p in sys.argv[1:4]),
               sys.argv[4], int(sys.argv[5]), sys.argv[6])
        print('INDEPENDENT_REPORT_CONSISTENCY: ' + sys.argv[6] + ' PASS')
