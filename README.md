# Latentverse

Latentverse is the C++17 library that [Splativerse](https://github.com/splativerse/splativerse) uses to generate worlds from a seed, combine them with authored data, and trace where each value came from.

Suppose you know a star's mass and want to generate the rest of its system. You can supply that one measurement, let the rules fill in the gaps, then ask which inputs a calculation used. If you revise the mass, you can run the same seed again and see what changes.

A **module** defines the objects, relationships, and rules for a particular domain. [Bodies](https://github.com/splativerse/bodies/tree/main/system) supplies the rules for star systems. This repository includes a small family tree so you can see how the graph works with just a few dates.

## Run the example

You'll need CMake 3.16 or later and a C++17 compiler. Python 3 enables two additional tests and the HTML schema viewer.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Generate a family with seed `3`. Ask when the founder's child `c1` was born, then try again with a different birth year for the founder.

```sh
./build/family 3 --why c1.born
./build/family 3 --set founder.born=1700 --why c1.born
```

| Input | Founder's birth year | Child's birth year | Age gap |
| --- | ---: | ---: | ---: |
| Seed 3 | 1712 | 1748 | 36 years |
| Seed 3 with the override | 1700 | 1736 | 36 years |

The [birth rule](family/family.cpp) draws an age between 18 and 42 and adds it to the parent's birth year. Both runs draw 36. Moving the founder's birth year back twelve years moves the child's birth year back twelve years too.

Each random draw depends on the entry's seed and the property's name. Reading properties in a different order or adding an unrelated property leaves existing draws alone. To reproduce a result, keep the seed, inputs, and generation rules together.

## Trace a value

An entry is an object with an ID, a kind, and a set of properties. In this example, `c1.c2` identifies the second child of `c1`. Each property records its origin.

| Origin | Meaning | Example |
| --- | --- | --- |
| `stated` | You supplied the value. | `founder.born=1700` |
| `drawn` | The rule used a seeded draw, possibly alongside other inputs. | The child's birth year |
| `follows` | The rule computed the value without drawing a number. | The year of death is the birth year plus the lifespan. |

Use `--why` for a readable explanation or `--inspect` for JSON. The `reads` list shows the properties that the rule accessed directly during this evaluation. Compare these two ways to get the same result.

```sh
./build/family 3 --set founder.age=60 --inspect founder.died
./build/family 3 --set founder.died=1772 --inspect founder.died
```

The first run reads `born` and `age` and calculates 1712 + 60. The second returns the year you supplied, so `reads` is empty.

## Explore and save a graph

```sh
./build/family 3 --table
./build/family --find 'born=1712' --seeds 10 --most 2
./build/family 3 --keep > build/family.jsonl
./build/family - --inspect founder.age < build/family.jsonl
```

The table shows one family. The search scans seeds 1 through 10 and prints up to two matches, followed by a summary. Results include public scalar values and their units. Missing values never match. Use explicit comparisons such as `children=0` to find zero values. Predicates on lists raise an error.

By default, `family` writes JSON Lines. Each entry has its own line. A property can hold a number, text, or a list of numbers. A missing value has `"value":null` and a reason under `none`.

When you read a file with `-`, the graph keeps your statements and evaluates the rules again. Use `--keep` to preserve the saved entries and their recorded draws across rule changes. Derived values still recompute. New generators won't add entries to a kept graph.

You can also write the input yourself. A bare value counts as a statement. The following input gives the founder a lifespan of 720 months, which the family module converts to 60 years.

```sh
echo '{"id":"founder","kind":"founder","seed":3,"age":"720 month"}' | ./build/family - --why founder.died
```

For a bounded draw, supply `least` or `most` alongside a null value. The [JSON Lines reader and writer](form.cpp) preserve extra metadata such as a source citation on a stated value. A rule can include a `note` when it extrapolates beyond its usual range.

## Resolve a local scene

The [scene example](scene/scene.cpp) works without a planetary module or a renderer. Give it a room and ask where the room belongs and which asset to load.

```sh
echo '{"id":"room","kind":"scene","asset":"showcase/minimal"}' | ./build/scene --resolve room
```

The result identifies the asset as `showcase/minimal` and gives the path from the root frame `world` to `room`. The host application handles loading the asset or running a generator.

Each scene specifies one logical ID, either `asset` or `generator`. Omit `parent` to place the scene under `world`. By default it shares its parent's origin. Supply all three offsets (`x`, `y`, `z`) in metres to move it.

Use `--path room` to inspect the hierarchy. The path also lists references to other entries. A property with a nonzero `targets` mask holds a single entry ID. Reading it checks that the target exists and has an allowed kind. References leave the parent hierarchy intact.

## Inspect the registered graph

Each executable can export its active schema without generating any entries. Open the resulting HTML files in a browser to compare the two examples.

```sh
./build/family --schema | python3 schema.py > build/family.html
./build/scene --schema | python3 schema.py > build/scene.html
```

The schema is the reference for the kinds, relationships, properties, units, and capabilities available in that run. The format version identifies the export format. The module version identifies the generation rules. In C++, use `graph::schemaOf(module)` or pass `&providers` as the second argument to include point queries. Formulas and callbacks live in the module's code.

## Use Latentverse in a C++ project

Add the checkout to your source tree, link your target to `graph`, and include [graph.h](graph.h).

```cmake
add_subdirectory(latentverse)
target_link_libraries(my_app PRIVATE graph)
```

Link `scene_graph` for local scene support. Embedded builds skip the family example and tests by default. Enable them with `-DLATENTVERSE_TESTS=ON`.

### Write a rule

A `graph::Module` defines the root ID, the kinds of entries it can contain, and the rules for their properties. Each rule declares the kinds it applies to, its unit, a description, and a function. For example, the family module calculates a year of death with this function.

```cpp
[](graph::Ask& a) { return a("born") + a("age"); }
```

A rule can read its own properties, its parent's (`a.up("born")`), the root's (`a.root("born")`), or another entry's (`a.of(other, "born")`). The graph evaluates each property on demand, caches the result, and reports dependency cycles. `a.dice()` returns the same draw on every call within a property. Give independent draws separate property names.

Use `Graph::find` to locate one entry and `Graph::get` to read a property. To change an input, apply `graph::state` before constructing a new graph. [family/main.cpp](family/main.cpp) shows how to expose a module through the shared command line.

### Register children

Each kind needs a unique name and a single unused bit. The first kind belongs to the root. A parent mask specifies which kinds may contain a child. Include the child's own bit to allow nesting, and give recursive generators a stopping condition.

| Registration | How a child enters the graph |
| --- | --- |
| `module.attach({bit, "scene"}, parents)` | Input supplies an ID and kind, plus an optional parent. No numbered IDs are reserved. |
| `module.offer({bit, "cloud"}, parents, "cloud-count", "cloud")` | A parent rule supplies a bounded, nonnegative count. The prefix reserves IDs such as `cloud1` and `cloud2`. |

Register the count rule before calling `offer`. Give each new kind a presence rule (`module.there`) and a sort key (`module.order`). A presence rule can reject a candidate with `Value::nothing(reason)`. Use `--all` to inspect rejected candidates.

The family module allows one birth per year for each parent. Its presence rule calls `a.ahead("age", "lived")` to check siblings that already qualified. Candidates pinned by a property in `module.placing` have priority, followed by descending lifespan, with ties broken by ID.

Modules can declare unit conversions, bounds on stated numbers, and consistency checks. A rule can also assign its output to a named `part`. Request that output with `--with PART`. Other rules can still read the property on demand.

### Register an extension

Call `Module::extend` with a unique name, a list of requirements, and an installation callback. Register prerequisites first. The graph checks kinds, parent-child relationships, property units, and provider capabilities before calling the installer on a copy of the module. A failed check or an exception leaves the original module unchanged. Keep external side effects out of the installer.

For example, a host can advertise the fields its engine accepts.

```sh
./build/scene --register demo "shape centre scale" --schema
```

This registers a capability without creating a shape. With a sibling Ray build, replace `demo "shape centre scale"` with `ray "$(../ray/build/ray --forms)"`. Each line names one form followed by its fields.

In C++, call `registerCapabilities` before installing consumers. Use `module.supports("demo", "shape", {"centre", "scale"})` to check an optional adapter. An extension that needs both fields should declare the requirement explicitly.

```cpp
graph::Requirement shape{
    graph::Requirement::Capability, "demo", "shape", {}, {"centre", "scale"}
};
```

Both fields must appear on the same form. Extra fields are allowed. A registered property satisfies a schema requirement even when a particular entry has no value for it.

### Sample a point in space and time

Use [sample.h](sample.h) when a measurement depends on where or when you ask. A sample keeps its results separate from the saved graph. This example reports the local x coordinate in metres.

```cpp
graph::Providers providers;
providers.add({"example.local-x", "m", kinds, [](graph::Sample& s, graph::Entry&) {
    return s.point.metres[0];
}});
graph::Sample sample(g, providers, {frameId, {3, 0, 0}, 12, 0});
const auto& observation = sample.inspect(targetId, "example.local-x");
```

Here `kinds` is the mask of eligible targets, and `g` is the graph. The sample is three metres along the frame's x axis, twelve seconds after the module's epoch, with a footprint radius of zero. The module defines how to transform coordinates between frames.

- **Results.** Check `observation.value.is()` before reading a measurement. The status distinguishes a measured zero from an unknown value, a missing provider, an inapplicable target, or an unsupported request. Invalid points, absent entries, duplicate registrations, and dependency cycles raise exceptions.
- **Scale.** A provider must opt into footprints and adjustable resolution separately. A 100 m radius can use a 2 m spatial filter. The observation can record the actual filter width, absolute uncertainty in the declared unit, and limits on interpretation.
- **Lifetime.** Register providers before sampling. Each sample caches results by target and property. Keep the graph, module, and providers alive for the sample's lifetime. Use separate graphs for concurrent workers.
- **Identity.** If the host labels a graph, supply both `Point::reality` and `Point::revision`. The host verifies that saved addresses belong to that graph.

See [family/sample.cpp](family/sample.cpp) for a complete example and [checks.h](checks.h) for the shared tests of query order, reproducibility, and saved graphs.

## License

[MIT](LICENSE)

### Audit a bounded group of point queries

Scope a `graph::SampleAudit audit(graph)` around the operation to examine.
The observer watches completed provider calls on this thread and graph.
Read `evaluations`, `cacheHits`, `repeated`, `changed` and `untracked` on the
observer. The default limits are 4,096 distinct keys and 16 change examples.
The optional second and third constructor arguments override those limits.

A second evaluation at the same target, provider, frame, position, time,
radius, resolution, reality and revision counts as a repeat. Changed
answers keep the before and after observations in `examples`. This includes
public values, observation metadata, provider revision and units. Opaque
payloads are deliberately excluded. The latest answer continues through
the graph normally. A cached read within one sample counts separately.
A change indicates a difference across evaluations. Its cause may be upstream.
Providers that apply explicit overrides should also report the author and
affected identities in their own result.
