"""YANG patterns (XSD regular expressions) become POSIX ones in Apteryx-XML"""
import ctypes
import importlib.util
from pathlib import Path

import pytest
from conftest import assert_xml_equal, dict_to_xml, pyang
from yang import Leaf, Module, Typedef

_spec = importlib.util.spec_from_file_location(
    "pyang_apteryx_xml", Path(__file__).resolve().parent.parent / "pyang-apteryx-xml.py")
plugin = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(plugin)

DOMAIN_NAME = (r'((([a-zA-Z0-9_]([a-zA-Z0-9\-_]){0,61})?[a-zA-Z0-9]\.)*'
               r'([a-zA-Z0-9_]([a-zA-Z0-9\-_]){0,61})?[a-zA-Z0-9]\.?)|\.')


def posix_match(pattern, value):
    """Whether value matches pattern, as Apteryx-XML matches them: with the C
    library's POSIX extended regular expressions, and all of the value"""
    libc = ctypes.CDLL(None)
    libc.regcomp.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
    libc.regexec.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_int]
    libc.regfree.argtypes = [ctypes.c_void_p]
    regex = ctypes.create_string_buffer(1024)
    REG_EXTENDED = 1
    assert libc.regcomp(regex, ("^(%s)$" % pattern).encode(), REG_EXTENDED) == 0, pattern
    try:
        return libc.regexec(regex, value.encode(), 0, None, 0) == 0
    finally:
        libc.regfree(regex)


@pytest.mark.parametrize("xsd, posix", [
    # An escaped character in a character class is written as itself
    (r'[a-zA-Z0-9\-_]+', r'[a-zA-Z0-9_-]+'),
    (r'[\.A-Za-z0-9_\-]{1,251}\.cfg', r'[.A-Za-z0-9_-]{1,251}\.cfg'),
    (r'[\\/]', '[\\/]'),
    (r'[!-\\]', '[!-\\]'),
    # ... where POSIX needs it to be: a ']' first, a '^' not first, a '-' last
    (r'[\]\[\^\-]+', r'[][^-]+'),
    (r'[\-\]a]', r'[]a-]'),
    (r'[^\]\^\w]+', r'[^][:alnum:]$+<=>^`|~^]+'),
    (r'[\^]+', r'\^+'),
    (r'[\^\-]', r'[-^]'),
    (r'[^\^]', r'[^^]'),
    (r'[\[:=.]+', r'[:=.[]+'),
    # A hyphen that is not escaped
    (r'[-+][0-9\.-]+', r'[+-][0-9.-]+'),
    (r'[a-zA-Z0-9-\.]{0,253}', r'[a-zA-Z0-9.-]{0,253}'),
    # Multi-character escapes
    (r'\d{4}-\d{2}-\d{2}', r'[0-9]{4}-[0-9]{2}-[0-9]{2}'),
    (r'\s\w', '[ \t\n\r][[:alnum:]$+<=>^`|~]'),
    (r'\D\S\W', '[^0-9][^ \t\n\r][^[:alnum:]$+<=>^`|~]'),
    (r'%[\p{N}\p{L}]+', r'%[[:digit:][:alpha:]]+'),
    (r'\p{Lu}\p{Ll}\p{Nd}\p{Z}\p{Zs}', r'[[:upper:]][[:lower:]][[:digit:]][ ][ ]'),
    (r'\P{L}\P{N}', r'[^[:alpha:]][^[:digit:]]'),
    (r'[^\d\-]+', r'[^0-9-]+'),
    (r'[\d\s]', '[0-9 \t\n\r]'),
    # Escaped characters that are not in a character class
    (r'a\-b\.c\|d\\e\(\)\[\]\{\}\?\*\+\^\$', r'a-b\.c\|d\\e\(\)\[\]\{\}\?\*\+\^\$'),
    (r'a\tb\nc\r', 'a\tb\nc\r'),
    # Nothing to convert, and anchors are left to anchor
    (r'[0-9]+|[a-z]+', r'[0-9]+|[a-z]+'),
    (r'^(0|1)$', r'^(0|1)$'),
    (r'(([0-9]|[1-9][0-9])\.){3}.{1,64}', r'(([0-9]|[1-9][0-9])\.){3}.{1,64}'),
    ('', ''),
])
def test_xsd_to_posix(xsd, posix):
    assert plugin.xsd_to_posix(xsd) == posix


@pytest.mark.parametrize("xsd", [
    r'\i\c*',               # XML name characters
    r'[\i]',
    r'\p{Sc}',              # Other categories, and blocks
    r'[\p{IsBasicLatin}]',
    r'\p{L',
    r'[a-z-[aeiou]]',       # Class subtraction
    r'[^\D]',               # What an escape does not match, in a character class
    r'[\S\W]',
    r'[+--]',               # Ranges that POSIX cannot have
    r'[\]-a]',
    r'[\^-a]',
    r'[[:alpha:]]+',        # POSIX, which is not XSD
    r'[]a]',
    r'[^]a]',
    r'[[]',
    r'[abc',                # Not complete
    r'[a\]',
    r'[]',
    'a\\',
    r'\q',
])
def test_xsd_to_posix_unsupported(xsd):
    with pytest.raises(ValueError):
        plugin.xsd_to_posix(xsd)


@pytest.mark.parametrize("xsd, valid, invalid", [
    # inet:domain-name: a '\' was allowed and a '-' was not
    (DOMAIN_NAME, ["ati.com", "ati-nz.com", "smtp-relay.ati-nz.com.", "."],
     ["-cat", "cat-", "ati\\nz.com", "ati]nz.com", "ati^nz.com"]),
    (r'[a-zA-Z][a-zA-Z0-9\-_]{0,63}', ["a", "D-l", "G-", "a_b-c"], ["-a", "A5\\B", "D]", "D^"]),
    # yang:date-and-time: a 'd' was a digit
    (r'\d{4}-\d{2}-\d{2}T\d{2}:\d{2}:\d{2}(\.\d+)?(Z|[\+\-]\d{2}:\d{2})',
     ["2026-12-23T10:41:00Z", "2026-12-23T10:41:00.5+13:00", "2026-12-23T10:41:00-01:00"],
     ["dddd-dd-ddTdd:dd:ddZ", "2026-12-23T10:41:00\\13:00", "2026-12-23"]),
    # The zone of inet:ip-address
    (r'%[\p{N}\p{L}]+', ["%eth0", "%p", "%1"], ["%{N}", "%eth-0", "%\\", "%"]),
    (r'\S+\s\w+', ["a-b c1", "a\tc", "a $+"], ["a  c", "a c-d", "a c_d", "SsS", "a c"[:2]]),
    (r'\D\S\W\P{L}', ["ab-1", "ab_1", "a\\ -"], ["1b-1", "a -1", "abc1", "ab-c", "DSWP"]),
    (r'[\]\[\^\-]+', ["][^-", "^", "-"], ["\\", "a", ""]),
    (r'[^\]\^\w]+', ["-_.", "\\"], ["-]", "-^", "-a", "-+", ""]),
    (r'[\^]+', ["^^"], ["a", "\\", ""]),
    (r'[\[:=.]+', ["[:=.["], ["a", "]", "\\"]),
    (r'[-+][0-9\.-]+', ["-1.5-2", "+1"], ["+1\\2", "1", "+"]),
    (r'a\-b\.c\|d', ["a-b.c|d"], ["a-bxc|d", "a-b.c", "d"]),
    (r'a\tb\nc\r', ["a\tb\nc\r"], ["atbncr", "a\\tb\\nc\\r"]),
    (r'[\\/]+', ["\\/"], ["a", "-"]),
    # Anchors anchor
    (r'^([a-zA-Z0-9_\-]{1,64})$', ["a-b_c"], ["a\\b", "^a$", ""]),
])
def test_xsd_to_posix_matches(xsd, valid, invalid):
    posix = plugin.xsd_to_posix(xsd)
    for value in valid:
        assert posix_match(posix, value), f"{value!r} should match {xsd} as {posix!r}"
    for value in invalid:
        assert not posix_match(posix, value), f"{value!r} should not match {xsd} as {posix!r}"


def test_xml_pattern_is_posix():
    yang = Module("example", children=[Leaf("test", "string", pattern=r"\\d{4}[a-z\\-_]+")]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "[0-9]{4}[a-z_-]+"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_typedef_pattern_is_posix():
    yang = Module("example", children=[
        Typedef("test-type", "string", pattern=r"%[\\p{N}\\p{L}]+"),
        Leaf("test", "test-type")
    ]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "%[[:digit:][:alpha:]]+"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_union_patterns_are_posix():
    yang = Module("example", children=[Leaf("test", "union", union_types=[
        r'string { pattern "[a-z\\-]+"; }', r'string { pattern "\\d+"; }'])]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "([a-z-]+)|([0-9]+)"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_pattern_not_converted():
    """A pattern that is not understood is kept as it is, with a warning"""
    yang = Module("example", children=[Leaf("test", "string", pattern=r"[a\\-]\\i+")]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": r"[a\-]\i+"}])
    stderr = []
    output = pyang(yang, format="apteryx-xml", stderr=stderr)
    assert_xml_equal(output, expected)
    assert "warning: pattern" in stderr[0]
    assert "is not converted to POSIX: \\i is not supported" in stderr[0]


def test_xml_pattern_converted_quietly():
    yang = Module("example", children=[Leaf("test", "string", pattern=r"[a\\-]+")]).render()
    stderr = []
    pyang(yang, format="apteryx-xml", stderr=stderr)
    assert "pattern" not in stderr[0]
