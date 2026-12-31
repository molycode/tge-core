# What a type says of itself: reflection, serialization and JSON

Each type that is saved, shown or sent is described once, beside the type. The compiler checks the description, and it is
there as constant data at run time. One reader and one writer go by it, and so do the editor's panels. The plan and its
sources are claude-global's `plans/rtti.md`.

| Target | Folder | What it is |
|---|---|---|
| `TgeReflection` | `tge/reflection/` | the description, its checks, the run-time view, equality, copying, what is wrong with a value. In `TgeCore` |
| `TgeJson` | `tge/json/` | JSON as a tree of nodes: a strict parser that says line and column, and a printer |
| `TgeSerialization` | `tge/serialization/` | described types from and to JSON texts, versions and their steps, what could not be taken |

The last two are outside `TgeCore`: a program that reads no such file links neither.

## Describing a type

In the module that owns the type, in a header beside it (`tge/light/description.hpp`):

```cpp
template <>
struct Tge::Reflection::SDescription<SFog> final
{
	static constexpr std::string_view name{ "fog" };
	static constexpr std::tuple       fields{
		SField{ "enabled", &SFog::enabled },
		SField{ "extinction", &SFog::extinction, { .unit = "/m", .min = 0.0, .formerly = "density" } },
	};
};
```

- **A member without a row does not compile**, once anything asks for the information of the type or of one it is inlined in, nor do
  two rows of one name, a name that is also a block's, or a former name that is another row's. The members of a plain struct are
  counted without reflection in the language; a type with a constructor of its own is taken at its word.
- **Names are the file's, never C++'s**, so code is renamed freely. A key that has to change keeps its old name as `formerly`,
  which is read and no longer written. A name with a dot in it is a key in a block: `bloom.enabled`. A value that becomes a block
  has the block's name as its former one: `bloom.intensity`, formerly `bloom`.
- **What a row may say** is `SFieldMeta`: unit, range, colour, a file's name, what kind of asset it names, whether it is saved and
  when it is written. Slider spans, labels and tooltips are the editor's.
- **A range is what a value has to keep to**, component by component and entry by entry of a list, not what a slider offers. It is
  compared in the value's own type, so the float a file's `0.1` gives keeps to a limit of 0.1. A number is finite, but for a field that
  says it takes infinity, which a file states as `null`.
- **`SInlined`** has a member's own fields read, written and shown as its owner's: a light's within its place in a scene.
- **Rules between fields** are `GetFault`, which says what is wrong as the end of a sentence, or nothing.
- **A type that keeps its members to itself** names a stand-in (`TStandIn`), as the exposure curve does its keys. A type that is a
  text in a file has `ToText` and `FromText`, as a GUID does. An enum lists its names. A type whose fields are known by their
  place, a curve's key, is a row (`isRow`).

## The run-time view

`GetTypeInfo<T>()` is a constant `STypeInfo`, made by the compiler, whose address tells the type from any other. Nothing registers
itself: a linker drops an object that does from a static library where nothing else in its file is used. No virtual call, no common
base, no generated code. What is done per frame does not go by it.

`AreEqual`, `Assign`, `FindFault` and `IsValid` go by the view, so that a type costs its description, some 120 bytes a field, and
almost no code.

**An override** is a type that holds some of another's fields as optionals, under the same names (`tge/reflection/overrides.hpp`):
`StateDifferences` states those that differ and `ApplyStated` puts them on a value. A name that is not the other's would be read,
written and never put on anything, so whoever describes one holds its names in a test.

## A type that a program does not have

A tool that does not link a game still has to show, check and write what the game defines.

- **A schema** (`Serialization::STypeSchema`) is a type's description as a file has it: `DescribeType` says it, and it is itself a
  described type, so it is read and written as any other.
- **`Serialization::CMadeType`** makes the type of its schema. Its `STypeInfo` is as good as a compiled one: whatever goes by the
  run-time view reads, writes, compares, copies and shows its values. It holds lists, optionals and rows as the JSON they are. Rules
  between fields (`GetFault`) are code and stay with whoever has the type. A made type is made once and outlives whoever keeps the
  address of its information. A field whose name could not stand in a file beside the others' is left out, which the compiler refuses
  of a compiled type (`AreNamesApart`), and a default that its field does not take is told of.
- **`Reflection::SRawValue`** is a value that only its owner knows, kept as the JSON it is in the file: one text for all that say the
  same.
- **`Reflection::CValue`** holds a value of a type that is known at run time only.

## One set of rules for every file

| In the file | What is done |
|---|---|
| A key is missing | the default |
| A value of the wrong type, out of its range, or a path where a file's name is meant | the default, with an issue |
| A field that breaks its type's rule | the default of the field that mends it, with an issue; where none does, the object is none. A required one is never guessed |
| An unknown key | passed over with an issue, which names the nearest one it knows. It is gone at the next save |
| A key or a block stated twice | the last one, with an issue; the first is not looked at |
| An entry of a list that lacks what its type requires | left out with an issue; where the entries are known by their number, the list is none |
| No JSON, or a version that is not read | the text is refused, and the reason says where |
| Written | what is not its default, numbers by the fewest digits that read back. An optional that holds only defaults is `{}` |
| No file can hold it: a number that is not finite, a name an enum lacks | left out with an issue |
| A text that is not UTF-8, as a file name on Linux may be | written with replacement characters, with an issue: what stands beside it, a guid, may still find it |

An **issue** (`SIssue`) says the line, the path (`models[3].position`) and what became of the value. `LogIssues` makes one warning of
each kind, however many there are of it, and of a file that is wrong throughout only the first thousand are kept.

**An issue also says what a save over the file would cost** (`EIssueKind`): something stated that was not read, a key that nobody
reads, or nothing. A key that is close to a known one counts as stated, as it may be a slip of it. A tool that writes many files unseen
asks for it by a `CIssueWatch`, which has every issue that is logged on its thread.

**A type's rule is asked once all of its fields are read.** Asked after each one, it would depend on the order of the keys: a small
reach is no fault under a swell that is stated two lines on.

## Formats and their versions

A kind of file is an `SFormat`: its noun, its version, its layout and an `SUpgrade` for each older version that is still read. A step
works on the nodes, before any field is read, and takes out what it has made something new of. Nobody has checked those nodes, so it
does. Where a step is missing, no version before the gap is read. A new version is for what `formerly` cannot do: two values that
became one, a value that is counted otherwise.

**A default that changes in the code changes every file that relied on it**, since files leave defaults out. A test beside each
format holds them as text (`tests/unit/test_descriptions.cpp`), so that such a change is meant: it is either right for every file, or
comes with a step that writes the old value into older ones.

## Why a JSON of our own

Five modules and two apps vendor nlohmann/json. In core it would have been a submodule in every consumer, and its header the larger
part of what a serializer takes to compile. What files need is small: a strict reader, a tree that a version's step can change, and a
printer. Measured on 2026-12-31 against the scene's reader and writer it replaced, GCC 16 and `-O3`, on the largest layer there is
(1.24 MiB, 2,835 models):

| | nlohmann and hand-made tables | this |
|---|---|---|
| Read | 8.6 ms | 3.8 ms, and 1.9 ms from its own shorter text of 0.72 MiB |
| Written | 6.0 ms | 3.2 ms |
| Code linked | 1,295 KB | 1,297 KB, and 54 KB of descriptions as data |
| Compiled, the three formats | 7.7 s | 5.2 s |

- **A number stays as its digits until a type asks for it.** Read as a double and rounded to a float it could be rounded twice.
- **A text nested deeper than 64 levels is refused**, as each level is a call: a file of a few megabytes of `[` would else end the
  program. A web program's stack is 64 KiB unless its link says otherwise, and the deepest text that is read takes under half of it.
  The writer holds to the same limit. No format of ours has ten levels.
