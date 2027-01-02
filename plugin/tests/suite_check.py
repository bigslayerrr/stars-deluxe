#!/usr/bin/env python3
"""Fails when "make run" would not run every program it builds.

  make -n run SUITE_CHECK=1 | suite_check.py Makefile

Reads make's own dry run of "run" (what make would really do) on stdin and the TESTS list from the
Makefile, and names every test in TESTS that no line of the dry run starts as ./build/<name>. On
1 Jan four "run:" lines with recipes of their own had replaced the suite's recipe and 152 of 212
tests were built but never run, with no error; two more were in TESTS with no run line at all."""
import re
import sys

makefile = sys.argv[1]
text = open(makefile, encoding='utf-8', errors='replace').read()
tests = []
for m in re.finditer(r'^TESTS\s*[:+]?=\s*(.*)$', text, re.M):
    tests += re.findall(r'\$\(OUT\)/([A-Za-z0-9_]+)', m.group(1))
ran = set(re.findall(r'(?:^|[\s;&|(])\./build/([A-Za-z0-9_]+)', sys.stdin.read(), re.M))
missing = [t for t in dict.fromkeys(tests) if t not in ran]
for t in missing:
    print('suite_check: %s is built but "make run" never runs it' % t)
if not tests:
    print('suite_check: no TESTS found in %s' % makefile)
print('suite_check: %d tests, %d run by "make run"' % (len(set(tests)), len(set(tests)) - len(missing)))
sys.exit(1 if missing or not tests else 0)
