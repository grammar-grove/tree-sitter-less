// Derived from tree-sitter-css. ~keep
module.exports = grammar({
  name: "less",

  extras: ($) => [/\s/, $.comment],

  externals: ($) => [$._descendant_operator, $._at_sigil],

  conflicts: ($) => [
    [$.at_keyword, $.variable],
    [$._property, $._selector],
    [$._mixin_call, $._selector],
    [$.mixin_def, $._mixin_name],
    [$.mixin_value, $._namespace_path],
  ],

  inline: ($) => [],

  rules: {
    stylesheet: ($) => repeat($._item),

    _item: ($) =>
      choice(
        $.rule_set,
        $.mixin_def,
        $.declaration,
        $.variable_def,
        $.mixin,
        $.extend_statement,
        $.call_statement,
        ";",
        $.import_statement,
        $.plugin_statement,
        $.supports_statement,
        $.charset_statement,
        $.keyframes_statement,
        $.media_statement,
        $.namespace_statement,
        $.at_rule,
      ),

    rule_set: ($) => seq(field("selectors", $.selectors), field("guard", optional($.guard)), field("rules", $.block)),

    mixin_def: ($) =>
      seq(
        field("name", choice($.class_selector, $.id_selector)),
        field("params", $.params),
        field("guard", optional($.guard)),
        field("rules", $.block),
      ),

    mixin: ($) => seq($._mixin_call, ";"),

    // A call that closes its block may leave out the `;`.
    last_mixin: ($) => $._mixin_call,

    _mixin_call: ($) =>
      prec.left(
        seq(
          field(
            "namespace",
            repeat(
              choice(
                seq(choice($.class_selector, $.id_selector), optional(choice(">", $._descendant_operator))),
                seq($.variable, optional(">")),
              ),
            ),
          ),
          field("name", $._mixin_name),
          field("args", optional($.arguments)),
          optional($.important),
        ),
      ),

    _mixin_name: ($) => choice($.class_selector, $.id_selector, $.variable),

    // `#namespace.mixin()[@result]` reads a value out of a mixin call.
    mixin_value: ($) =>
      prec.left(
        2,
        seq(
          field("namespace", repeat(seq(choice($.class_selector, $.id_selector), optional(">")))),
          field("name", choice($.class_selector, $.id_selector)),
          field("args", $.arguments),
        ),
      ),

    extend_statement: ($) => seq($.nesting_selector, ":extend(", sep1(",", $._selector), ")", ";"),

    _last_call_statement: ($) => $.call_expression,

    // `each(@list, { ... });` and other calls used as statements.
    call_statement: ($) => seq($.call_expression, ";"),

    import_statement: ($) =>
      seq(
        "@import",
        field("options", optional(prec(1, seq("(", sep(",", alias($.identifier, $.import_option)), ")")))),
        field("import", choice($.string_value, $.call_expression, $.variable)),
        field("queries", optional($._query_list)),
        ";",
      ),

    _query_list: ($) => prec.right(seq(repeat1($._list_query), repeat(seq(",", repeat1($._list_query))))),

    // `@layer base.reset;` names a nested layer.
    _list_query: ($) =>
      choice(
        $._query,
        alias(token(/[a-zA-Z_-][a-zA-Z0-9_-]*(\.[a-zA-Z_-][a-zA-Z0-9_-]*)+/), $.keyword_query),
        alias($._query_call, $.call_expression),
      ),

    // `url-prefix()`: the `(` touches the name, unlike that of `@container name (width > 1px)`.
    _query_call: ($) =>
      seq(field("name", alias($.identifier, $.function_name)), field("args", alias($._query_arguments, $.arguments))),

    _query_arguments: ($) => seq(token.immediate("("), optional($._value), ")"),

    plugin_statement: ($) =>
      prec.right(
        seq(
          "@plugin",
          optional(seq("(", sep(",", alias($.identifier, $.import_option)), ")")),
          field("plugin", choice($.string_value, $.call_expression, $.variable)),
          ";",
        ),
      ),

    supports_statement: ($) => seq("@supports", $._query, $.block),
    namespace_statement: ($) =>
      seq(
        "@namespace",
        field("prefix", optional(alias($.identifier, $.namespace_name))),
        field("namespace", choice($.string_value, $.call_expression)),
        ";",
      ),

    keyframes_statement: ($) =>
      seq(
        field("keyword", alias(choice("@keyframes", /@[-a-z]+keyframes/), $.keyword)),
        field("name", choice(alias($.identifier, $.keyframes_name), $.variable, $.string_value)),
        $.block,
      ),

    media_statement: ($) => seq("@media", sep1(",", $._query), $.block),

    charset_statement: ($) => seq("@charset", $._value, ";"),

    at_rule: ($) =>
      choice(
        seq($.at_keyword, field("queries", optional($._query_list)), choice(";", $.block)),
        // Only `@page` takes a pseudo class: after any other `@name`, a `:` starts a variable value.
        seq(
          alias("@page", $.at_keyword),
          optional(alias($.identifier, $.tag_name)),
          field("queries", optional($.pseudo_class_selector)),
          $.block,
        ),
      ),

    at_keyword: ($) => seq($._sigil, $._identifier),

    // The `@` of a variable or an unknown at-rule. The scanner holds it back before `@media`, `@import` and the other
    // words with their own rules, so that `@media-width` is one variable name.
    _sigil: ($) => alias($._at_sigil, "@"),

    // Queries

    _query: ($) =>
      choice(
        alias($.identifier, $.keyword_query),
        $.variable,
        $.string_value,
        $.feature_query,
        $.binary_query,
        $.unary_query,
        $.selector_query,
        $.parenthesized_query,
      ),

    feature_query: ($) => seq("(", alias($.identifier, $.feature_name), ":", repeat1($._value), ")"),

    // Also the range syntax: `(width >= 500px)`.
    parenthesized_query: ($) => seq("(", choice($._query, alias($._range, $.binary_expression)), ")"),

    // No general values here: a value word would swallow the `:` of `(max-width: 1px)`.
    _range: ($) =>
      seq(
        $._range_operand,
        choice(">=", "<=", ">", "<", "="),
        $._range_operand,
        optional(seq(choice(">=", "<=", ">", "<"), $._range_operand)),
      ),

    _range_operand: ($) => choice(alias($.identifier, $.plain_value), $.variable, $.integer_value, $.float_value),

    binary_query: ($) => prec.left(seq($._query, choice("and", "or"), $._query)),

    unary_query: ($) => prec(1, seq(choice("not", "only"), $._query)),

    selector_query: ($) => seq("selector", "(", $._selector, ")"),

    // Blocks

    block: ($) =>
      seq(
        "{",
        field("stmts", repeat($._item)),
        optional(
          choice(
            alias($.last_declaration, $.declaration),
            alias($.last_mixin, $.mixin),
            alias($._last_call_statement, $.call_statement),
          ),
        ),
        "}",
      ),

    declaration: ($) => seq($._property, field("value", optional($._list_value)), ";"),

    last_declaration: ($) => seq($._property, field("value", $._list_value)),

    // `+:` and `+_:` merge the values of repeated properties.
    _property: ($) =>
      seq(
        // `*zoom` is the legacy IE property hack.
        field(
          "property",
          choice(alias($.identifier, $.property_name), alias(token(/\*[a-zA-Z_][a-zA-Z0-9_-]*/), $.property_name)),
        ),
        optional(field("merge", choice("+", "+_"))),
        ":",
      ),

    // Guards

    guard: ($) => seq("when", sep1(",", $._guard_expression)),

    _guard_expression: ($) =>
      choice($._guard_parenthesized_expression, $.call_expression, $.guard_unary_expression, $.guard_binary_expression),

    _guard_parenthesized_expression: ($) => seq("(", $._value, ")"),

    guard_unary_expression: ($) =>
      prec.left(seq(field("op", choice("not", "only")), field("expr", $._guard_expression))),

    guard_binary_expression: ($) =>
      prec.left(
        seq(field("left", $._guard_expression), field("op", choice("and", "or")), field("right", $._guard_expression)),
      ),

    // Variables

    variable: ($) => seq($._sigil, field("name", alias($._identifier, $.variable_name))),

    expand_variable: ($) => seq("@@", field("name", alias($._identifier, $.variable_name))),

    variable_def: ($) =>
      prec(
        1,
        seq(
          field("name", $.variable),
          ":",
          choice(
            seq(field("value", choice($._value, alias($._variable_list, $.compound_value))), ";"),
            // Preferred over a block value followed by an empty statement.
            prec.dynamic(1, prec.right(seq(field("value", $.block), optional(";")))),
          ),
        ),
      ),

    // A list written one item a line may end with a comma.
    _variable_list: ($) => seq($._value, ",", optional(choice($._value, $._variable_list))),

    // `@{name}` and `${property}`, also nested (`@{a-@{b}}`) and with a lookup (`@{map[key]}`).
    interpolated_variable: ($) =>
      seq(
        choice("@{", "${"),
        field("name", alias($._identifier, $.variable_name)),
        repeat(choice($._immediate_interpolation, token.immediate(/[a-zA-Z0-9_-]+/))),
        optional(seq(token.immediate("["), optional($._index), "]")),
        "}",
      ),

    identifier: ($) =>
      prec.right(
        seq(
          choice($._identifier, $.interpolated_variable),
          repeat(
            choice(
              token.immediate(/([a-zA-Z0-9_\u0080-\uffff-]|\\[^\n])+/),
              alias($._immediate_interpolation, $.interpolated_variable),
            ),
          ),
        ),
      ),

    _immediate_interpolation: ($) =>
      seq(
        choice(token.immediate("@{"), token.immediate("${")),
        field("name", alias($._identifier, $.variable_name)),
        "}",
      ),

    // `$color` reads the value of the `color` property.
    property_variable: (_) => /\$@?[a-zA-Z_-][a-zA-Z0-9_-]*/,

    plain_value: ($) => $._plain_value_cont,

    _plain_value_cont: ($) =>
      prec.left(seq($._plain_value, optional($.interpolated_variable), optional($._plain_value_cont))),

    selectors: ($) => seq($._root_selector, repeat(seq(",", $._root_selector))),

    _root_selector: ($) => choice($._selector, $.leading_combinator_selector),

    _selector: ($) =>
      choice(
        alias($.identifier, $.tag_name),
        $.universal_selector,
        $.nesting_selector,
        $.compound_selector,
        $.descendant_selector,
        $.child_selector,
        $.sibling_selector,
        $.adjacent_sibling_selector,
        $.attribute_selector,
        $.slash_selector,
        $.id_selector,
        $.class_selector,
        $.pseudo_class_selector,
        $.pseudo_element_selector,
        $.integer_value,
        $.float_value,
      ),

    universal_selector: ($) => prec(-1, "*"),

    // `&-suffix` appends to the parent selector.
    nesting_selector: ($) =>
      prec.right(seq("&", optional(field("suffix", alias(token.immediate(/[a-zA-Z0-9_-]+/), $.suffix))))),

    // `> li` inside a block is relative to the parent selector.
    leading_combinator_selector: ($) => prec.left(seq(field("op", choice(">", "~", "+")), field("child", $._selector))),

    compound_selector: ($) => prec.right(2, seq($._selector, repeat1(prec.right(2, $._selector)))),

    descendant_selector: ($) =>
      prec.left(seq(field("ancestor", $._selector), $._descendant_operator, field("descendant", $._selector))),

    child_selector: ($) => prec.left(seq(field("parent", $._selector), ">", field("child", $._selector))),

    sibling_selector: ($) => prec.left(seq(field("left", $._selector), "~", field("right", $._selector))),

    adjacent_sibling_selector: ($) => prec.left(seq(field("left", $._selector), "+", field("right", $._selector))),

    slash_selector: ($) => $._slash_identifier,

    id_selector: ($) =>
      prec.left(
        seq(
          "#",
          field(
            "name",
            choice(alias($.identifier, $.id_name), alias(token.immediate(/[0-9][a-zA-Z0-9_-]*/), $.id_name)),
          ),
        ),
      ),

    class_selector: ($) => prec.left(seq(".", field("name", alias($.identifier, $.class_name)))),

    pseudo_class_selector: ($) =>
      seq(
        ":",
        field("name", alias($.identifier, $.class_name)),
        field("args", optional(alias($.pseudo_class_arguments, $.arguments))),
      ),

    // Only numbers and selectors: a value word would swallow `picture:has` in `:not(picture:has(img))`.
    pseudo_class_arguments: ($) =>
      seq(token.immediate("("), sep(",", choice($._selector, repeat1($._pseudo_value))), ")"),

    _pseudo_value: ($) =>
      choice(
        $.variable,
        // `n+2` of `:nth-child()`.
        alias(token(prec(3, /-?n\s*[+-]\s*\d+/)), $.plain_value),
      ),

    pseudo_element_selector: ($) => seq("::", field("name", alias($.identifier, $.tag_name))),

    attribute_selector: ($) =>
      seq(
        "[",
        field("name", alias($.identifier, $.attribute_name)),
        optional(seq(field("op", choice("=", "~=", "^=", "|=", "*=", "$=")), field("value", $._value))),
        "]",
      ),

    arguments: ($) =>
      prec.left(
        seq(
          "(",
          sep(choice(",", ";"), choice($._value, $.keyword_argument, $.spread_argument, alias("%", $.keyword))),
          optional(choice(",", ";")),
          ")",
        ),
      ),

    keyword_argument: ($) => seq(field("var", $.variable), ":", field("value", $._value)),

    spread_argument: ($) => seq($.variable, "..."),

    params: ($) =>
      prec.left(
        seq(
          "(",
          sep(
            choice(",", ";"),
            choice(
              $.keyword_param,
              $.variadic_param,
              alias($.identifier, $.plain_value),
              $.variable,
              $.string_value,
              $.integer_value,
              $.color_value,
            ),
          ),
          optional(choice(",", ";")),
          ")",
        ),
      ),

    keyword_param: ($) => seq(field("var", $.variable), ":", field("value", $._value)),

    variadic_param: ($) => seq(optional($.variable), "..."),

    // A comma separated list, such as the values of `transition`. Only where a comma cannot mean anything else.
    _list_value: ($) => choice($._value, alias($._comma_value, $.compound_value)),

    _comma_value: ($) => seq($._value, repeat1(seq(",", $._value))),

    _value: ($) => prec.right(1, choice($.block, $.compound_value, $._single_value)),

    _single_value: ($) =>
      choice(
        alias($._literal, $.keyword),
        alias($.identifier, $.plain_value),
        $.plain_value,
        $.variable,
        $.expand_variable,
        $.negated_value,
        $.parenthesized_value,
        $.javascript_value,
        $.mixin_value,
        $.grid_value,
        $.color_value,
        $.float_value,
        $.integer_value,
        $.string_value,
        $.important_value,
        $.call_expression,
        $.binary_expression,
        $.index_expression,
        $.property_variable,
        $.anonymous_mixin,
      ),

    // `.(@value, @key) { ... }` and `#(@value) { ... }`, as passed to `each()`.
    anonymous_mixin: ($) => seq(choice(".(", "#("), sep(choice(",", ";"), $.variable), ")", $.block),

    compound_value: ($) =>
      prec.left(seq($._single_value, sep1(optional($._descendant_operator), prec.left($._single_value)))),

    // Named grid lines: `[full-start] 1fr [full-end]`.
    grid_value: ($) => seq("[", repeat(alias($.identifier, $.plain_value)), "]"),

    negated_value: ($) => prec(2, seq("-", choice($.variable, $.parenthesized_value))),

    // Inline JavaScript: `\`...\`` or escaped `~\`...\``.
    javascript_value: (_) => token(seq(optional("~"), "`", /[^`]*/, "`")),

    parenthesized_value: ($) => prec.left(seq("(", $._value, ")")),

    important_value: ($) => prec.right(seq($._value, $.important)),

    important: (_) => token(seq("!", /\s*/, "important")),

    color_value: ($) => seq("#", token.immediate(prec(1, /[0-9a-fA-F]{3,8}/))),

    string_value: ($) => choice($._escaped_string_value, $._string_value),

    _escaped_string_value: ($) =>
      choice(
        seq(
          "~",
          token.immediate('"'),
          repeat(choice(/([^"\n]|\\(.|\n))/, $._string_misc_characters, $.interpolated_variable)),
          '"',
        ),
        seq(
          "~",
          token.immediate("'"),
          repeat(choice(/([^'\n]|\\(.|\n))/, $._string_misc_characters, $.interpolated_variable)),
          "'",
        ),
      ),

    _string_value: ($) =>
      choice(
        seq('"', repeat(choice(/([^"\n]|\\(.|\n))/, $._string_misc_characters, $.interpolated_variable)), '"'),
        seq("'", repeat(choice(/([^'\n]|\\(.|\n))/, $._string_misc_characters, $.interpolated_variable)), "'"),
      ),

    _string_misc_characters: ($) => token(prec(2, choice(/@[^\{]/, "//", "/*", "*/"))),

    integer_value: ($) => seq(token(prec(1, seq(optional(choice("+", "-")), /\d+/))), optional($.unit)),

    float_value: ($) =>
      seq(
        token(
          prec(
            2,
            seq(
              optional(choice("+", "-")),
              /\d*/,
              choice(seq(".", /\d+/), seq(/[eE]/, optional("-"), /\d+/), seq(".", /\d+/, /[eE]/, optional("-"), /\d+/)),
            ),
          ),
        ),
        optional($.unit),
      ),

    unit: ($) => token.immediate(prec(1, /[a-zA-Z%]+/)),

    call_expression: ($) =>
      prec.left(
        1,
        choice(
          seq(field("name", alias($.identifier, $.function_name)), field("args", $.arguments)),
          // The legacy IE `progid:` filter.
          seq(
            field("name", alias(token(prec(3, /progid:[a-zA-Z0-9.]+/)), $.function_name)),
            field("args", $.arguments),
          ),
          // The `%()` format function. One token, so that the `%` of `10%)` stays a unit.
          seq(
            field("name", alias(token(prec(3, "%(")), $.function_name)),
            field("args", alias($._format_arguments, $.arguments)),
          ),
          // An unquoted `url()` may hold `//`, `;` and `,`.
          seq(
            field("name", alias(token(prec(3, "url(")), $.function_name)),
            field("args", alias($._url_arguments, $.arguments)),
          ),
        ),
      ),

    _format_arguments: ($) => seq(sep(",", $._value), ")"),

    _url_arguments: ($) =>
      seq(
        choice(
          alias(token.immediate(prec(3, /([^)"'@~$\s]|@\{[a-zA-Z0-9_\[\]-]+\})([^)\\\s]|\\.)*/)), $.plain_value),
          // A data URI may be wrapped over lines.
          alias(token.immediate(prec(4, /\s*data:[^)"']*/)), $.plain_value),
          optional($._value),
        ),
        ")",
      ),

    binary_expression: ($) =>
      prec.left(
        seq(
          field("left", $._single_value),
          field("op", choice("+", "-", "/", "./", "*", "%", ">=", "<=", "=<", ">", "<", "=")),
          field("right", $._single_value),
        ),
      ),

    index_expression: ($) =>
      seq(
        field(
          "target",
          choice($._single_value, $.class_selector, $.id_selector, alias($._namespace_path, $.mixin_value)),
        ),
        token.immediate("["),
        field("index", optional($._index)),
        "]",
      ),

    _index: ($) => choice($.variable, $.expand_variable, $.property_variable, alias($.identifier, $.property_name)),

    _namespace_path: ($) =>
      prec.left(seq(choice($.class_selector, $.id_selector), repeat1(choice($.class_selector, $.id_selector)))),

    _literal: ($) => choice("true", "false", "from", "to"),

    // Backslash escapes (`.hidden\@s`, `\9`) and non-ASCII letters are part of a name.
    _identifier: ($) => /([a-zA-Z_\u0080-\uffff-]|\\[^\n])([a-zA-Z0-9_\u0080-\uffff-]|\\[^\n])*/,

    _slash_identifier: ($) => /\/[a-zA-Z-_][a-zA-Z0-9-_]*\//,

    comment: (_) =>
      token(
        choice(
          seq("//", /[^\r\n]*/),
          // A block comment ends at the first `*/` and does not nest: any non-star, or a run of stars followed by
          // neither a star nor a slash, then the closing run of stars and the slash.
          seq("/*", /([^*]|\*+[^*/])*\*+/, "/"),
        ),
      ),

    _plain_value: ($) =>
      token(
        seq(
          repeat(
            choice(
              /[-_]/,
              /\/[^\*\s,;!{}()\[\]@]/, // Slash not followed by a '*' (which would be a comment)
            ),
          ),
          /[a-zA-Z]/,
          repeat(
            choice(
              /[^/\s,;!{}()\[\]@]/, // Not a slash, not a delimiter character
              /\/[^\*\s,;!{}()\[\]@]/, // Slash not followed by a '*' (which would be a comment)
            ),
          ),
        ),
      ),
  },
});

function sep(separator, rule) {
  return optional(sep1(separator, rule));
}

function sep1(separator, rule) {
  return seq(rule, repeat(seq(separator, rule)));
}
