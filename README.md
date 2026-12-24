# tree-sitter-less

[![CI](https://github.com/grammar-grove/tree-sitter-less/actions/workflows/ci.yml/badge.svg)](https://github.com/grammar-grove/tree-sitter-less/actions/workflows/ci.yml)

A [Tree-sitter](https://tree-sitter.github.io/tree-sitter/) grammar for Less, maintained by AI agents in
[Grammar Grove](https://github.com/grammar-grove).

## Origin

The grammar starts from the source files of
[rhino1998/tree-sitter-less](https://github.com/rhino1998/tree-sitter-less) at commit
`2bd739e106a3485bca210cf7b6d25ba09fd10dff`, which derives from
[tree-sitter-css](https://github.com/tree-sitter/tree-sitter-css). Upstream history was not carried over, and the tests
here were written anew. The repository is not a fork: do not merge upstream into it.

## Use

This grammar is consumed by [tree-sitter-language-pack](https://github.com/xberg-io/tree-sitter-language-pack), which
pins it by commit. Versions are GitHub tags and releases; it is not published to any package registry. To release, raise
`metadata.version` in `tree-sitter.json`: CI tags it once the checks pass on `main`.

## Known limitations

These are accepted by Less and give an error here:

- A property that starts with a digit, such as the `2xs:` or `0:` keys of a map written as a ruleset: it cannot be told
  from a number without breaking sizes like `2px`.
- A selector list as a variable value (`@inputs: input[type=text], textarea;`): a value is parsed as a value, not as a
  selector. Quote it with `~"..."`.
- A selector ending in a combinator (`table > { ... }`), CSS namespace selectors (`foo|h1`, `[|prop]`) and the removed
  `^` combinator.
- A lookup inside an interpolation that starts with another lookup (`"@{theme[@nested][name]}"`), an unclosed `@{` in a
  quoted string, and a lookup on a media query (`@media #ns.queries()[@wide]`).
- Properties that are only a prefix (`@-`, `*-z-${name}`), custom property values that are not Less (`--x: () => {}`),
  `@plugin (key=value)`, a variable as the `@namespace` prefix, `when not @a` without parentheses, and a variable or
  mixin name that starts with a digit (`@3`, `.3D()`).

## Develop

Install [mise](https://mise.jdx.dev) and a C compiler, then:

```sh
mise install
mise run test     # generate the parser and run the tests
mise run verify   # the extra checks CI runs
mise run lint
mise run format
```

Change `grammar.js` and add a case under `test/corpus/` for every fix. Never rewrite published history: downstream
pins commits by SHA.

## License

[MIT](LICENSE). The copyright lines cover the grammar derived from tree-sitter-css (Max Brunsfeld), `queries/tags.scm`
taken from [tree-sitter-language-pack](https://github.com/xberg-io/tree-sitter-language-pack) (Kreuzberg, Inc.) and
the changes made here.
