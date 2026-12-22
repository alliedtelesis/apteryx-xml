# Apteryx-XML
An Apteryx database schema defined in XML

## Requires
```
apteryx glib-2.0 libxml2 jansson lua cunit pyang xsltproc
```

## Building
```
make
make test
make install
```

The model of the YANG library (`ietf-yang-library`, in `yang/` with the models
it imports) is built with the pyang plugin and installed with the others in
`/etc/apteryx/schema`, so that every server can serve `/yang-library`.

## Schema definition
```xml
<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema"
  targetNamespace="https://github.com/alliedtelesis/apteryx"
  xmlns="https://github.com/alliedtelesis/apteryx"
  elementFormDefault="qualified">
  <xs:element name="VALUE">
    <xs:complexType>
      <xs:attribute name="name" type="xs:string" use="required" />
      <xs:attribute name="value" type="xs:string" use="required" />
      <xs:attribute name="help" type="xs:string" use="optional" />
    </xs:complexType>
  </xs:element>
  <xs:element name="PROVIDE">
  </xs:element>
  <xs:element name="INDEX">
  </xs:element>
  <xs:element name="WATCH">
  </xs:element>
  <xs:element name="NODE">
    <xs:complexType>
      <xs:sequence>
        <xs:element ref="NODE" minOccurs="0" maxOccurs="unbounded" />
        <xs:element ref="VALUE" minOccurs="0" maxOccurs="unbounded" />
        <xs:element ref="WATCH" minOccurs="0" maxOccurs="1" />
        <xs:element ref="PROVIDE" minOccurs="0" maxOccurs="1" />
        <xs:element ref="INDEX" minOccurs="0" maxOccurs="1" />
      </xs:sequence>
      <xs:attribute name="name" type="xs:string" use="required" />
      <xs:attribute name="default" type="xs:string" use="optional" />
      <xs:attribute name="pattern" type="xs:string" use="optional" />
      <xs:attribute name="help" type="xs:string" use="optional" />
      <xs:attribute name="mode" use="optional">
        <xs:simpleType>
          <xs:restriction base="xs:string">
            <xs:pattern value="(p|x|hx|[rhwc]{1,4})"/>
          </xs:restriction>
        </xs:simpleType>
      </xs:attribute>
    </xs:complexType>
  </xs:element>
  <xs:element name="SCRIPT">
  </xs:element>
  <xs:element name="MODULE">
    <xs:complexType>
      <xs:sequence>
        <xs:element ref="SCRIPT" minOccurs="0" maxOccurs="unbounded"/>
        <xs:element ref="NODE" minOccurs="0" maxOccurs="unbounded"/>
      </xs:sequence>
    </xs:complexType>
  </xs:element>
  </xs:schema>
```

### Example
```xml
<?xml version="1.0" encoding="UTF-8"?>
<MODULE xmlns="https://github.com/alliedtelesis/apteryx"
    xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"
    xsi:schemaLocation="https://github.com/alliedtelesis/apteryx
    https://github.com/alliedtelesis/apteryx/releases/download/v2.10/apteryx.xsd">
    <NODE name="test" help="this is a test node">
        <NODE name="debug" mode="rw" default="0" help="Debug configuration" pattern="^(0|1)$">
            <VALUE name="disable" value="0" help="Debugging is disabled" />
            <VALUE name="enable" value="1" help="Debugging is enabled" />
        </NODE>
        <NODE name="list" help="this is a list of stuff">
            <NODE name="*" help="the list item">
                <NODE name="name" mode="rw" help="this is the list key"/>
                <NODE name="type" mode="rw" default="1" help="this is the list type">
                    <VALUE name="big" value="1"/>
                    <VALUE name="little" value="2"/>
                </NODE>
                <NODE name="sub-list" help="this is a list of stuff attached to a list">
                    <NODE name="*" help="the sublist item">
                        <NODE name="i-d" mode="rw" help="this is the sublist key"/>
                    </NODE>
                </NODE>
            </NODE>
        </NODE>
        <NODE name="trivial-list" help="this is a simple list of stuff">
            <NODE name="*" help="the list item" />
        </NODE>
    </NODE>
</MODULE>
```

## Lua library

### Set/Get
```lua
api = require('apteryx-xml').api('/PATH/TO/SCHEMA/')
api.test.debug = 'enable'
assert(api.test.debug == 'enable')
api.test.debug = nil
assert(api.test.debug == 'disable')
```
### Lists
```lua
api = require('apteryx-xml').api('/PATH/TO/SCHEMA/')
api.test.list('cat-nip').sub_list('dog').i_d = '1'
assert(api.test.list('cat-nip').sub_list('dog').i_d == '1')
api.test.list('cat-nip').sub_list('dog').i_d = nil
assert(api.test.list('cat-nip').sub_list('dog').i_d == nil)
```
### Search
```lua
api = require('apteryx-xml').api('/PATH/TO/SCHEMA/')
api.test.list('cat-nip').sub_list('dog').i_d = '1'
api.test.list('cat-nip').sub_list('cat').i_d = '2'
api.test.list('cat-nip').sub_list('mouse').i_d = '3'
api.test.list('cat_nip').sub_list('bat').i_d = '4'
api.test.list('cat_nip').sub_list('frog').i_d = '5'
api.test.list('cat_nip').sub_list('horse').i_d = '6'
cats1 = api.test.list('cat-nip').sub_list()
assert(#cats1 == 3)
cats2 = api.test.list('cat_nip').sub_list()
assert(#cats2 == 3)
api.test.list('cat-nip').sub_list('dog').i_d = nil
api.test.list('cat-nip').sub_list('cat').i_d = nil
api.test.list('cat-nip').sub_list('mouse').i_d = nil
api.test.list('cat_nip').sub_list('bat').i_d = nil
api.test.list('cat_nip').sub_list('frog').i_d = nil
api.test.list('cat_nip').sub_list('horse').i_d = nil
```

## Conversion between other formats

### Generate paths in C header file format

```shell
./xml2c <module>.xml
```

### Convert between YANG and Apteryx-XML

* YANG enumerations assume an implcicit pattern, so patterns on Apteryx-XML enumerations are discarded
* YANG leaf-lists are subtly different to Apteryx-XML simple lists in that there is no name/value pair
* YANG has no concept of visibility, so mode=h becomes mode=r
* Apteryx-XML does not support range (all checking is via regex patterns)
* An Apteryx-XML pattern is a POSIX extended regular expression, and a YANG pattern an XSD one. From YANG to
  Apteryx-XML the XSD escapes are rewritten as POSIX: `\d`, `\s`, `\w`, `\p{L}`, `\p{N}` (and `\D`, `\S`, `\W`,
  `\P{..}` outside a character class), `\n`, `\r`, `\t`, and an escaped character such as `\-` in a character
  class (`[a-z\-_]` becomes `[a-z_-]`). Only ASCII is considered. `^` and `$` are left to anchor, as in POSIX. A
  pattern with anything else that is not POSIX (`\i`, `\c`, other categories, class subtraction) is kept as it is,
  with a warning

*From YANG to Apteryx-XML*

```shell
pyang --plugindir . -f apteryx-xml <module>.yang
```

*From YANG to C header file format*

```shell
pyang --plugindir . -f cpaths <module>.yang
```

*From Apteryx-XML to YANG*

```shell
xsltproc --stringparam prefix <module> xml2yin.xsl <module>.xml | pyang -f yang
```

## YANG features
The models are loaded with the YANG features that are enabled, and the nodes of
the others left out: a node whose `if-feature` is false cannot be read, written
or seen in the schema, and a model left with no nodes of its own is left out
altogether. One build of the models can so serve devices that offer different
features: the device decides what it offers when it loads them, and nothing is
decided when they are built.

`sch_load_modules` loads only the modules named in a table, each with only the
features of it the table enables (model name to a set of feature names). With
no table every model is loaded with every feature, as `sch_load` loads them.

The table is what a YANG library (ietf-yang-library, RFC 8525) lists: the
modules a server implements and the features of each that it supports.
`sch_yang_library_modules` reads it from a `/yang-library` tree, and
`sch_yang_library_create` makes the `/yang-library` tree of loaded models, with
a `content-id` that is the same for the same modules and features.
`sch_modules_with_features` makes the table from a list of features (a name in
every model that declares it, `model:name` only in that model), and
`sch_yang_library_changes` works out what to write to change one `/yang-library`
tree into another. So whatever decides what a device offers writes
`/yang-library`, and every server loads what it lists.

`apteryx-yang-library` writes the YANG library of the models in a path, with
the features named on its command line enabled (a name in every model that
declares it, `model:name` only in that model; with none named, every feature),
leaving out the models named with `-x`. It writes only what changed, and
nothing if nothing did, and prints the content-id; `-n` prints the YANG library
instead of writing it. Whatever decides what a device offers runs it when that
changes, and on a system where nothing does it is run once at boot:

```
apteryx-yang-library -m /etc/apteryx/schema ntp radius ietf-system:local-users
```

A model's `features` are those it declares (the pyang plugin writes them all);
once loaded, they are those of them that are enabled, as the servers advertise
them. pyang's `--features` is deprecated: it leaves out the nodes of the
features it does not list, so a device cannot enable them.

`sch_ref` takes a reference to loaded models and `sch_free` drops one, so a
server can load the models again when the YANG library changes while requests in
progress go on with those they started with.

## MAP files
The concept behind *.map files is that they allow the user to specify where data for a particular model
is stored in the apteryx database. The files are simple text files with two columns separated be a space.
The first column specifies a namespace URI and the second column specifies the top level node name for the model
in the apteryx database. For example, a map file with the following line:-

http://openconfig.net/yang/system /oc-sys:system

would specify that all openconfig system model data should be stored in the apteryx database under the node /oc-sys:system
Comment lines start with the # character.

The *.map should be saved in the same directory as the input XML files .
