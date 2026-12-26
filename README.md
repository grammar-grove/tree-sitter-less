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

## Limitations

- Templates that are not Less until rendered (`<%= name %>`, `{{name}}`, front matter) are not parsed.
- A guard with a comma inside its parentheses (`when (@a > 1, @a < 10)`) is not parsed.
- A detached call with arguments used as a value (`@x: @name(@list);`) and a detached ruleset whose keys are
  punctuation (`<: %3c;`) are not parsed.

## Use

This grammar is consumed by [tree-sitter-language-pack](https://github.com/xberg-io/tree-sitter-language-pack), which
pins it by commit. Versions are GitHub tags and releases; it is not published to any package registry. To release, raise
`metadata.version` in `tree-sitter.json`: CI tags it once the checks pass on `main`.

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
