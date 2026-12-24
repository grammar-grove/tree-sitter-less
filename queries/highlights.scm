(comment) @comment

(tag_name) @tag
(nesting_selector) @tag
(universal_selector) @tag

[
  "~"
  ">"
  "+"
  "-"
  "*"
  "/"
  "%"
  "="
  "^="
  "|="
  "~="
  "$="
  "*="
  ">="
  "<="
  "<"
  "and"
  "or"
  "not"
  "only"
] @operator

(class_name) @property
(id_name) @property
(namespace_name) @property
(property_name) @property
(feature_name) @property

(attribute_selector (plain_value) @string)
(attribute_name) @attribute

(pseudo_element_selector (tag_name) @attribute)
(pseudo_class_selector (class_name) @attribute)

(function_name) @function

((property_name) @variable
  (#match? @variable "^--"))
((plain_value) @variable
  (#match? @variable "^--"))

(variable_name) @variable
(variable) @variable
(expand_variable) @variable
(params (variable) @variable.parameter)
(params (keyword_param (variable) @variable.parameter))

[
  "@media"
  "@import"
  "@charset"
  "@namespace"
  "@supports"
  "@plugin"
  "when"
  "from"
  "to"
  ":extend("
] @keyword
(keyword) @keyword
(at_keyword) @keyword
(important) @keyword

["true" "false"] @boolean

(string_value) @string
(javascript_value) @string.special
(color_value) @string.special

(integer_value) @number
(float_value) @number
(unit) @type

["," ":" ";"] @punctuation.delimiter
(id_selector "#" @punctuation.delimiter)

(property_variable) @variable
(permissive_value) @string.special
