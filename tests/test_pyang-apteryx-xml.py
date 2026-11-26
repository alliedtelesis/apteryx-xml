import pytest
from conftest import assert_xml_equal, dict_to_xml, pyang
from yang import Leaf, Module, Typedef


def test_tree_basic_format():
    yang = """
    module example {
        namespace "http://example.com/example";
        prefix ex;
        container test-container {
            leaf test-leaf {
                type string;
            }
        }
    }
    """
    print(yang)
    output = pyang(yang, format="tree")
    expected_lines = [
        "module: example",
        "  +--rw test-container",
        "     +--rw test-leaf?   string"
    ]
    for line in expected_lines:
        assert line in output, f"Expected line not found: {line}"


def test_xml_basic_format():
    yang = """
    module example {
        namespace "http://example.com/example";
        prefix ex;
        container test-container {
            leaf test-leaf {
                type string;
            }
        }
    }
    """
    print(yang)
    expected = """<?xml version='1.0' encoding='UTF-8'?>
    <MODULE xmlns="http://example.com/example" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:schemaLocation="https://github.com/alliedtelesis/apteryx-xml https://github.com/alliedtelesis/apteryx-xml/releases/download/v1.2/apteryx.xsd" model="example" namespace="http://example.com/example" prefix="ex">
        <NODE name="test-container">
            <NODE name="test-leaf" mode="rw"/>
        </NODE>
    </MODULE>
    """
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_string():
    yang = Module("example", children=[Leaf("test", "string")]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_boolean():
    yang = Module("example", children=[Leaf("test", "boolean")]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "children": [{"tag": "VALUE", "name": "true", "value": "true"}, {"tag": "VALUE", "name": "false", "value": "false"}]}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def run_range(type, range):
    yang = Module("example", children=[Leaf("test", type)]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "range": range}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_int8():
    run_range("int8", "-128..127")


def test_xml_int16():
    run_range("int16", "-32768..32767")


def test_xml_int32():
    run_range("int32", "-2147483648..2147483647")


def test_xml_int64():
    yang = Module("example", children=[Leaf("test", "int64")]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "(-([0-9]{1,18}|[1-8][0-9]{18}|9([01][0-9]{17}|2([01][0-9]{16}|2([0-2][0-9]{15}|3([0-2][0-9]{14}|3([0-6][0-9]{13}|7([01][0-9]{12}|20([0-2][0-9]{10}|3([0-5][0-9]{9}|6([0-7][0-9]{8}|8([0-4][0-9]{7}|5([0-3][0-9]{6}|4([0-6][0-9]{5}|7([0-6][0-9]{4}|7([0-4][0-9]{3}|5([0-7][0-9]{2}|80[0-8]))))))))))))))))|([0-9]{1,18}|[1-8][0-9]{18}|9([01][0-9]{17}|2([01][0-9]{16}|2([0-2][0-9]{15}|3([0-2][0-9]{14}|3([0-6][0-9]{13}|7([01][0-9]{12}|20([0-2][0-9]{10}|3([0-5][0-9]{9}|6([0-7][0-9]{8}|8([0-4][0-9]{7}|5([0-3][0-9]{6}|4([0-6][0-9]{5}|7([0-6][0-9]{4}|7([0-4][0-9]{3}|5([0-7][0-9]{2}|80[0-7])))))))))))))))))"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_uint8():
    run_range("uint8", "0..255")


def test_xml_uint16():
    run_range("uint16", "0..65535")


def test_xml_uint32():
    run_range("uint32", "0..4294967295")


def test_xml_uint64():
    yang = Module("example", children=[Leaf("test", "uint64")]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "([0-9]{1,19}|1([0-7][0-9]{18}|8([0-3][0-9]{17}|4([0-3][0-9]{16}|4([0-5][0-9]{15}|6([0-6][0-9]{14}|7([0-3][0-9]{13}|4([0-3][0-9]{12}|40([0-6][0-9]{10}|7([0-2][0-9]{9}|3([0-6][0-9]{8}|70([0-8][0-9]{6}|9([0-4][0-9]{5}|5([0-4][0-9]{4}|5(0[0-9]{3}|1([0-5][0-9]{2}|6(0[0-9]|1[0-5])))))))))))))))))"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_decimal64():
    yang = Module("example", children=[Leaf("test", "decimal64", fraction_digits=2, value_range="-100.00..100.00")]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_pattern_string():
    yang = Module("example", children=[Leaf("test", "string", pattern="[a-zA-Z0-9\\-]+")]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "[a-zA-Z0-9\\-]+"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)

@pytest.mark.skip(reason="Not supported yet")
def test_xml_two_pattern_string():
    yang = Module("example", children=[Leaf("test", "string", pattern=["[a-z]+", "[0-9]+"])]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "([a-z]+)([0-9]+)"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_typedef():
    yang = Module("example", children=[
        Typedef("test-type", "string", pattern="[a-zA-Z0-9\\-]+"),
        Leaf("test", "test-type")
    ]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "[a-zA-Z0-9\\-]+"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_union_strings_no_patterns():
    yang = Module("example", children=[Leaf("test", "union", union_types=["string", "string"])]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


@pytest.mark.skip(reason="We dont add wildcard for non string matches")
def test_xml_union_strings_one_pattern():
    yang = Module("example", children=[Leaf("test", "union", union_types=['string { pattern "1|2"; }', 'string'])]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "(1|2)|(.*)"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_union_strings():
    yang = Module("example", children=[Leaf("test", "union", union_types=['string { pattern "1|2"; }', 'string { pattern "3|4"; }'])]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "(1|2)|(3|4)"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_union_int():
    yang = Module("example", children=[Leaf("test", "union", union_types=['int8', 'uint8'])]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "((-([1-9][0-9]?|1[01][0-9]|12[0-8])|0|([1-9][0-9]?|1[01][0-9]|12[0-7])))|((0|([1-9][0-9]?|1[0-9]{2}|2[0-4][0-9]|25[0-5])))"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)

def test_xml_union_union_strings():
    yang = Module("example", children=[
        Typedef("type1", "union", union_types=[
            'string { pattern "1|2"; }',
            'string { pattern "3|4"; }'
        ]),
        Typedef("type2", "union", union_types=[
            'string { pattern "5|6"; }',
            'string { pattern "7|8"; }'
        ]),
        Leaf("test", "union", union_types=[
            "type1",
            "type2"
        ])
    ]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "((1|2)|(3|4))|((5|6)|(7|8))"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)

def test_xml_enum():
    yang = Module("example", children=[Leaf("test", "enumeration", enumeration=["up", "down", "testing"])]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "children": [
        {"tag": "VALUE", "name": "up", "value": "0"},
        {"tag": "VALUE", "name": "down", "value": "1"},
        {"tag": "VALUE", "name": "testing", "value": "2"},
    ]}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)

def test_xml_enum_names():
    yang = Module("example", children=[Leaf("test", "enumeration", enumeration=["up", "down", "testing"])]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "children": [
        {"tag": "VALUE", "name": "up", "value": "up"},
        {"tag": "VALUE", "name": "down", "value": "down"},
        {"tag": "VALUE", "name": "testing", "value": "testing"},
    ]}])
    output = pyang(yang, format="apteryx-xml", extra_args=["--enum-name"])
    assert_xml_equal(output, expected)

def test_xml_union_range_enum():
    yang = Module("example", children=[Leaf("test", "union", union_types=[
            'uint16 { range "0 | 1..35537 | 35539..35540"; }',
            'enumeration { enum  none { description "do not use this feature"; } } '])]).render()
    print(yang)
    # none is stored as 0, which its pattern accepts
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "(0|([1-9][0-9]{0,3}|[12][0-9]{4}|3[0-4][0-9]{3}|35[0-4][0-9]{2}|355[0-2][0-9]|3553[0-7])|355(39|40))|(none|0)", "children":[{"tag": "VALUE", "name": "none", "value": "0", "help": "do not use this feature"}]}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)

def test_xml_union_range_enum_names():
    yang = Module("example", children=[Leaf("test", "union", union_types=[
            'uint16 { range "0 | 1..35537 | 35539..35540"; }',
            'enumeration { enum  none { description "do not use this feature"; } } '])]).render()
    print(yang)
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "(0|([1-9][0-9]{0,3}|[12][0-9]{4}|3[0-4][0-9]{3}|35[0-4][0-9]{2}|355[0-2][0-9]|3553[0-7])|355(39|40))|(none)", "children":[{"tag": "VALUE", "name": "none", "value": "none", "help": "do not use this feature"}]}])
    output = pyang(yang, format="apteryx-xml", extra_args=["--enum-name"])
    assert_xml_equal(output, expected)

@pytest.mark.parametrize("length, pattern", [
    ("1..64", ".{1,64}"),
    ("8", ".{8}"),
    ("min..32", ".{0,32}"),
    ("4..max", ".{4,}"),
    ("0 | 2..3", "(.{0}|.{2,3})"),
])
def test_xml_string_length(length, pattern):
    yang = f"""
    module example {{
        namespace "http://example.com/example";
        prefix example;
        leaf test {{
            type string {{
                length "{length}";
            }}
        }}
    }}
    """
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": pattern}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


def test_xml_string_length_and_pattern():
    # A pattern cannot be combined with a length, so the pattern wins
    yang = """
    module example {
        namespace "http://example.com/example";
        prefix example;
        leaf test {
            type string {
                length "1..8";
                pattern "[a-z]*";
            }
        }
    }
    """
    expected = dict_to_xml("example", [{"name": "test", "mode": "rw", "pattern": "[a-z]*"}])
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)


SUBMODULE = """
submodule example-sub {
    belongs-to example {
        prefix example;
    }
    container test {
        leaf one {
            type string;
        }
    }
}
"""


def test_xml_submodule():
    # The submodule's nodes are the module's, once
    yang = """
    module example {
        namespace "http://example.com/example";
        prefix example;
        include example-sub;
        leaf two {
            type string;
        }
    }
    """
    expected = dict_to_xml("example", [
        {"name": "test", "children": [{"name": "one", "mode": "rw"}]},
        {"name": "two", "mode": "rw"},
    ])
    output = pyang(yang, format="apteryx-xml", files={"example-sub": SUBMODULE})
    assert_xml_equal(output, expected)


def test_xml_augment_submodule():
    # An augment of a node a submodule defines
    yang = """
    module other {
        namespace "http://other.com/other";
        prefix other;
        import example {
            prefix example;
        }
        augment "/example:test" {
            leaf three {
                type string;
            }
        }
    }
    """
    module = """
    module example {
        namespace "http://example.com/example";
        prefix example;
        include example-sub;
    }
    """
    expected = """<?xml version='1.0' encoding='UTF-8'?>
    <MODULE xmlns="http://other.com/other" xmlns:example="http://example.com/example" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:schemaLocation="https://github.com/alliedtelesis/apteryx-xml https://github.com/alliedtelesis/apteryx-xml/releases/download/v1.2/apteryx.xsd" model="other" namespace="http://other.com/other" prefix="other">
        <example:NODE name="test">
            <NODE name="three" mode="rw"/>
        </example:NODE>
    </MODULE>
    """
    output = pyang(yang, format="apteryx-xml", files={"example": module, "example-sub": SUBMODULE})
    assert_xml_equal(output, expected)


@pytest.mark.parametrize("ytype, range, low, high", [
    ("uint8", "min..10", 0, 10),
    ("uint32", "484..max", 484, 4294967295),
    ("int8", "min..max", -128, 127),
])
def test_xml_range_min_max(ytype, range, low, high):
    # A range limit may be the type's own minimum or maximum
    yang = f"""
    module example {{
        namespace "http://example.com/example";
        prefix example;
        leaf test {{
            type {ytype} {{
                range "{range}";
            }}
        }}
    }}
    """
    explicit = yang.replace(range, f"{low}..{high}")
    assert_xml_equal(pyang(yang, format="apteryx-xml"), pyang(explicit, format="apteryx-xml"))


def test_xml_union_enum_values():
    # An enum in a union is stored as its value, which its pattern accepts too
    yang = """
    module example {
        namespace "http://example.com/example";
        prefix example;
        leaf test {
            type union {
                type enumeration {
                    enum any { value 0; }
                }
                type uint8 {
                    range "1..4";
                }
            }
        }
    }
    """
    output = pyang(yang, format="apteryx-xml", extra_args=["--enum-name"])
    assert 'pattern="(any|0)|([1-4])"' in output, output
    assert '<VALUE name="any" value="0"' in output, output


@pytest.mark.parametrize("leaf_type, attribute, value", [
    ('port { range "1..65535"; }', "range", "1..65535"),
    ('name { length "1..8"; }', "pattern", ".{1,8}"),
    ("short;", "range", "0..1000"),
    ("shorter;", "range", "0..1000"),
])
def test_xml_derived_restrictions(leaf_type, attribute, value):
    # A restriction on a derived type (or a typedef of a typedef) is the leaf's
    typedefs = """
        typedef port { type uint16; }
        typedef name { type string; }
        typedef short { type uint16 { range "0..1000"; } }
        typedef shorter { type short; }
    """
    yang = ('module example { namespace "http://example.com/example"; prefix example; ' + typedefs +
            ' leaf test { type ' + leaf_type + ' } }')
    output = pyang(yang, format="apteryx-xml")
    assert f'{attribute}="{value}"' in output, output


def test_xml_rpc_input_leaf_list():
    # An rpc's input leaf-list is writable, as an input leaf is
    yang = """
    module example {
        namespace "http://example.com/example";
        prefix example;
        rpc test {
            input {
                leaf-list names {
                    type string;
                }
            }
        }
    }
    """
    output = pyang(yang, format="apteryx-xml")
    print(output)
    assert '<NODE name="*" mode="w" help="List of names"/>' in output


def test_xml_list_without_key():
    # A list without a key has an empty key, so its entries are keyed by their position
    yang = """
    module example {
        namespace "http://example.com/example";
        prefix example;
        container test {
            config false;
            list hop {
                leaf type {
                    type string;
                }
            }
        }
    }
    """
    expected = """<?xml version='1.0' encoding='UTF-8'?>
    <MODULE xmlns="http://example.com/example" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:schemaLocation="https://github.com/alliedtelesis/apteryx-xml https://github.com/alliedtelesis/apteryx-xml/releases/download/v1.2/apteryx.xsd" model="example" namespace="http://example.com/example" prefix="example">
        <NODE name="test">
            <NODE name="hop">
                <NODE name="*" key="" help="List of hop">
                    <NODE name="type" mode="r"/>
                </NODE>
            </NODE>
        </NODE>
    </MODULE>
    """
    output = pyang(yang, format="apteryx-xml")
    assert_xml_equal(output, expected)
