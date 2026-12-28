# latentverse

The graph behind [Splativerse](https://github.com/splativerse/splativerse). It builds entries out of entries by rules, brings data from any source into one form, and gives the same answer wherever and in whatever order you look.

- An entry has a name, values with a unit, and for each value where it comes from: stated by somebody, drawn from a seed, or following from others.
- Nothing is changed in place. Whoever says something new says it under their own name, and what follows from it is worked out again.
- It knows nothing of stars, planets or plants. Plugins bring those along, as modules.

A graph can contain authored entries, generated entries or both. With the same rules and stated inputs, a seed reproduces the same draws for each entry and property. Modules define which kinds can exist and how they relate. [A family over some generations](family/family.cpp) is the example, with ten rules. Star systems are a larger one, in [bodies](https://github.com/splativerse/bodies).

```sh
cmake -B build && cmake --build build && ctest --test-dir build
./build/family 3 --table
./build/family 3 --set c1.genes=bb --why c1.c1.eyes
```

## A scene with no domain modules

Build the `scene` target with C++17 and CMake. It links the [local scene code](scene/scene.cpp) and the graph. An application that only wants graph evaluation can still link `graph` alone.

```sh
./build/scene --schema
echo '{"id":"room","kind":"scene","asset":"showcase/minimal"}' | ./build/scene --resolve room
```

The local graph has a root frame named `world` and named scenes. A scene inherits its parent's origin or supplies all three offsets `x`, `y` and `z` in metres. Its source is one logical `asset` or `generator` ID. Resolution checks the selected path and returns a source observation. The host decides how to materialize it. The graph never launches a generator or opens an asset file.

Use `--path ID` to inspect the placement hierarchy from the implicit frame to an entry. A rule with a nonzero `targets` mask declares a single reference by ID. Reading the rule checks existence and target kind. The path reports these references alongside each entry without following them as parents. The schema exports their permitted target kinds. A module defines any stronger conditions, such as whether two entries may reference one another.

The host can register an engine's vocabulary. For example, with a sibling Ray checkout, inspect the same graph with Ray's rendering and simulation forms.

```sh
./build/scene --register ray "$(../ray/build/ray --forms)" --schema | python3 schema.py > scene.html
```

Each line supplies a form followed by any field names the engine advertises. The export keeps these declarations under `capabilities`, separate from world kinds. An advertised form says nothing about which entities exist. A field list can be partial.
In C++, call `registerCapabilities` before installing consumers. An extension that declares `{Requirement::Capability, "ray", "physics"}` fails registration if the provider or form is absent. Independent modules can operate with no engine present.

## Inspect the registered graph

The executable exports the vocabulary assembled for that run. The family example below uses the common `graph::run` interface. The local scene resolver has its own commands, including `--path` and `--resolve`.

```sh
./build/family --schema > family-schema.json
python3 schema.py < family-schema.json > family-schema.html
./build/family 3 --inspect c1.eyes
./build/family 3 --set c1.eyes=green --inspect c1.eyes
```

`--schema` emits one JSON object without generating a population.
Its format version describes the export. The module version describes its generation rules.
In C++, use `schemaOf(module, &providers)` to include a point registry, or `schemaOf(module)` without one.

- `root`, `kinds` and `edges` describe legal parent and child kinds. Each generated relationship names a count rule and ID prefix. Explicit attachments need neither. The module's `presence` rule decides which candidates exist and `order` sorts siblings.
- `properties` gives each rule's applicable kinds, unit, stated numeric range when declared, explanation, optional output part and conditional output flag. A missing bound is unbounded. `conversions` lists unit factors. `placing` lists statements that pin a generated candidate.
- `providers` lists transient properties, their applicable kinds, units and footprint support. Provider callbacks and rule formulas remain executable code.
- `mutations` describes the core input model. Each application chooses which operations to expose. `state` applies a statement to input before graph construction. Read the input again to recompute what follows. Keeping a world preserves its membership and retained draws. There is no general in-place edit API.

`--inspect ID.NAME` reports the resolved value, parent, origin and direct property reads recorded by `Ask` for that evaluation.
An observed dependency is conditional on this input. Setting the result directly can remove every read.
Use the ordinary JSON Lines output for actual entries and their parent IDs, and `--why` for a human explanation.
Validating arbitrary C++ rules still requires evaluating them.

## What a module brings

A `graph::Module` ([graph.h](graph.h)) holds the assembled vocabulary. Several independent extensions can register against it. A repository can supply several extensions.

- **kinds:** the root's kind first. Each names what grows out of it: a kind, the property that says how many may begin there, and the letter for their ids: `c1.c2` is the second child of the first. Several kinds may grow side by side. A kind may grow out of itself, as people do. Then a rule has to end it.
- **rules:** the table of properties. A row has a name, a unit, the kinds that have it, its odds or relation with the source, and a formula.
- **there:** the property that says whether an entry is there, or why not. **order** sorts the entries that grow out of one.
- **placing:** whoever states one of these properties wants the entry to be there, so it goes before all that is drawn.
- **part:** a rule that takes long can name one. It is printed only with `--with PART`, and worked out whenever another rule asks.
- **ranges** of what a person may state, such as a mass above 0. What lies outside is refused with the range.
- **units** that a person may write, a **check** for what contradicts itself, and the **columns** of the table for people.

`graph::run(module, count, given)` is the whole command line.

## How a formula asks

A formula gets an `Ask` and asks for what it needs: `a("mass")` of its own entry, `a.up("mass")` of the parent, `a.root("age")` of the root, `a.of(other, "mass")` of any other. The answer is worked out then, once. Nobody writes down an order, and a circle is an error. `a.dice()` gives one number from 0 to 1 that depends only on the entry and the property, so a new property moves no old value. A value is drawn if its formula rolled dice, and follows if it did not. It is a number, a word or a list of numbers.

`a.ahead("mass", "fits")` lists the entries beside this one that were settled before it, stated ones first and then the heaviest, as far as they found a place. That is how some give way to others.

`find("c1.c2")` works out only the way there and what the rules ask for. Printing works out all of it.

A seed search matches and returns public scalar values even when a provider caches an internal calculation on the same value. Missing values cannot match. Use an explicit comparison such as `amount=0` or `flag=no` to find zero or a negative answer. A predicate on a list reports an error. Each result pairs its `values` with `units` from the same rules. An empty unit means the rule declares none. Search results never include the private calculation.

## The form

One entry stands on each line as JSON, each with what grew out of it behind it.

```json
{"id":"c1.c2","kind":"child","parent":"c1","born":{"value":1771,"unit":"year","origin":"drawn"}}
```

- **Origin** is `stated`, `drawn` or `follows`. What does not exist has `"value":null` and the reason under `none`. A `note` says where a relation was used outside of its range.
- **Read again,** only what is stated counts, and the rest is worked out anew. A bare `"born":1771` is a stated value, and `"age":"30 month"` brings its unit.
- **An id of one's own** joins the others. Without a `parent` it grows out of the root.
- **`least` and `most`** beside `"value":null` are limits: the value is drawn once, from the part of its odds that lies within them.
- **`kept`** with a date in the first line keeps all entries and drawn values as they are, also under a later version.
- **What nobody knows** beside a stated value, such as `source`, comes out again word for word.

## Named children and point queries

A module can declare what it needs with `Module::extend`. Supply a unique extension name, its requirements and an installation callback. Register prerequisites first. The graph checks required kinds, directed parent-child relationships, properties with exact units and capability forms by provider before invoking the callback on a copy. A failed check or a thrown exception leaves the original module unchanged. Register only module data inside the callback. Side effects outside the copy cannot be rolled back.
The schema exports these declarations under `extensions`. They concern the schema itself. A property that exists but has no value on one instance still satisfies registration.

Use `module.supports("engine", "shape", {"centre", "scale"})` to check an
optional adapter before loading it. An adapter that depends on both fields
also declares `{Requirement::Capability, "engine", "shape", {}, {"centre", "scale"}}`
in its requirements. The fourth argument is the property unit, unused
here. Both fields must belong to the same form. Additional fields are
allowed. Omit the list when presence of the form alone suffices.
The schema shows the required subset under `extensions[].requires[].fields`
and the provider's full offer under `capabilities[].forms[].fields`.

Applications can extend a copy of a module before constructing a graph.
`module.attach({bit, "scene"}, parents)` registers a kind for explicitly named children.
Choose a free single bit and a mask of legal parents. Include the new bit in the mask to permit nested instances.
Register the new kind's rules, including the module's presence and sort properties, and make sure its checks handle the new kind.
An empty growth count generates no entries and reserves no numbered IDs.
A named child supplies `id`, `kind` and a `parent` (the root by default).
The graph rejects duplicate kind names and bits, unknown parent bits and invalid parent relationships in JSON Lines.

For generated children, first register a parent count rule, then call `module.offer({bit, "cloud"}, parents, "cloud-count", "cloud")`.
The prefix reserves numbered child IDs within those parents. Supply a bounded nonnegative integer count, a presence rule for each candidate and the other rules for its kind.
A candidate may ask about the parent's facts before making a seeded draw. Return `Value::nothing(reason)` from the presence rule when it has no place.
Use stable names for each independent draw. A kept graph retains its list of entries, so adding a generator does not populate it retroactively.
Both registration helpers compose an ordinary C++ module before construction. No native libraries are loaded from world files.

Use [sample.h](sample.h) for properties that vary with the observer's point or time.
`Graph::get` remains the source of facts for an entry. Sampling leaves those facts and the saved graph unchanged.

```cpp
graph::Providers rules;
rules.add({"example.local-x", "m", kinds, [](graph::Sample& s, graph::Entry&) {
    return s.point.metres[0];
}});
graph::Sample at(g, rules, {frameId, {3, 0, 0}, 12, 0});
const auto& value = at.get(targetId, "example.local-x");
```

- Register qualified names once, with a unit, applicable kinds and a callback. A provider that supports an area must opt in and document its statistic. The last two point arguments are seconds from the module's epoch and footprint radius in metres.
- The point's frame and the target can differ. A module defines its frames and transformations. Providers can request other properties with `s.get(id, name)` and facts with `s.graph.get(entry, name)`.
- Check `value.is()` before reading the result. Missing providers, incompatible kinds and unsupported footprints give `Value::nothing(reason)`. Unknown or absent entries, invalid requests, duplicate registrations and dependency cycles raise exceptions.
- Finish registration before sampling. Keep the module, graph and providers alive through every request. Each sample memoizes by target and property. References to answers live until that sample ends. Use separate graphs for concurrent workers because evaluating graph facts can populate caches.

### Inspect a measurement

`sample.inspect(target, name)` returns an observation. Its `value` is the
same object returned by `sample.get(target, name)`. The explicit status
distinguishes a measured zero from an unknown value, a missing provider,
an inapplicable target or an unsupported request. An existing provider
returning `Value::nothing` defaults to unknown. Providers can return
`Observation::absent` with a more precise status and a reason.

The host may identify the resolved graph with both `Point::reality` and
`Point::revision`. These are labels supplied by the host. Graph selection
and verifying that a saved address belongs to that graph remain host
responsibilities. `radius` bounds the footprint. The optional positive
`resolutionM` requests a spatial filter. A provider must explicitly
advertise support for each. For example, a hundred-metre footprint can
be sampled with two-metre filters. The reported resolution describes the
filter actually used. Absolute uncertainty is in the provider's unit.
Leave it absent unless the model supplies an estimate. The optional
validity description records limits on interpretation.

[The sample test](family/sample.cpp) exercises this without a renderer or a planetary module.

## Tests

[checks.h](checks.h) holds what has to be true for any module: any order of asking, a new property, one changed cause, out and in again, kept, any entry as the root. The test of a module calls it with a few stated values of its own.

[form.cpp](form.cpp) is the only file that knows how the data is written and read.

## In a project of one's own

It needs CMake 3.16 and a compiler for C++17, and nothing else. A CMake project takes the folder with `add_subdirectory(latentverse)`, links the target `graph` and includes `graph.h`. There, the example and the tests are built only with `-DLATENTVERSE_TESTS=ON`.

## License

MIT, see [LICENSE](LICENSE).
