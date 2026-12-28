# Working on Latentverse

The graph evaluates registered kinds, relationships, values and point
queries. Keep domain vocabulary, UI, media processing and program dispatch
in their providers and hosts.

- Treat the assembled schema as the contract. Export it from the running
  module and use schema.py to inspect it. Keep independent copies of the
  schema out of prose. See [registration and examples](README.md).
- Validate extension requirements before publication. Check missing
  dependencies, independent registration order, explanatory traces,
  missing values and the smallest local scene without domain modules.
  If an adapter reads particular fields, declare them on its capability
  requirement. Test a partial offer as well as an absent provider.
- Tools may consume graph data through the host. Graph documents describe
  data and capabilities. Keep Python execution, file permissions and
  command registration outside graph evaluation. See the
  [programming guide](https://github.com/splativerse/splativerse/blob/main/programs/README.md).
- Configure and build as in README.md. Check ./build/scene --schema and
  the relevant CTest area among graph, sample, local-scene and schema.
