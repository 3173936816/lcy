# Coding Standards

These rules apply to new and changed code. Existing files that do not comply are left alone unless they are already being edited.

## General

- C++11, header-only, no third-party dependencies.
- Follow the structure, naming, and error handling of `lcy/asio` and `lcy/bytra/http`.
- Allman braces for functions and classes: opening brace on its own line.
- `switch` keeps its opening brace on the same line as the `switch`, matching `lcy/bytra/http`.
- New `bytra` code uses 4-space indentation, matching the public `lcy/bytra/http` headers. Do not mix tabs and spaces in one file. (`lcy/asio` uses tabs in places; that is existing style, not a reason to introduce tabs into `bytra`.)
- Do not use `std::vector` unless necessary; use `std::list` instead for sequences.
- Prefer pass-by-value + `std::move` for parameters. Use `const&` only when the parameter is explicitly read-only.

## Switch

`case` and `default` labels are indented one level inside the `switch`. Put a space before the colon.

```cpp
switch ( value ) {
    case first : {
        ...
        break;
    }
    default : {
        ...
    }
}
```

Macro-generated `case` labels must land at the same indentation as hand-written ones.

## Template parameters

More than one template parameter goes on its own line. The closing `>` goes on its own line.

```cpp
template <
    typename First,
    typename Second,
    typename Third
>
class example;
```

A single template parameter stays on one line.

When an out-of-class member definition names a class template with three or more parameters and the qualified name is long, split the class template-id as well:

```cpp
template <
    typename First,
    typename Second,
    typename Third
>
void example<
    First,
    Second,
    Third
>::method()
{
}
```

## Constructors

A short constructor may be written on one line. A longer initializer list may wrap, but when the body is empty, write `{}` immediately after the last initializer (or directly after the parameter list when there is no initializer list). Never put the empty braces on their own line.

```cpp
// Short: one line
example(int value) : value_(value) {}

// Longer: short initializer lists may share a line
example(int first, int second) :
    first_(first), second_(second) {}

// Long initializer list: keep the empty body on the last initializer line
example(int first, int second, int third) :
    first_(first),
    second_(second),
    third_(third) {}

// Do not put an empty body on its own line
example(int value) :
    value_(value)
{
}
```

Prefer the more elegant layout. Do not force one initializer per line when the list is short; wrap to one per line only when the list is long or the lines would become unwieldy.

Add `explicit` to a single-argument constructor whenever implicit conversion is not intended.

```cpp
explicit widget(int value) : value_(value) {}
```

## Class templates

Inside a class template, typedef each template parameter as `<parameter>_type` in its own `public:` section, and use those typedefs in member declarations and definitions. The typedef section contains only typedefs; start a new `public:` section before constructors and member functions.

When the template parameter is a function or callable, typedef it as `<operation>_func_type` using the operation it performs, for example `read_func_type`, `write_func_type`, `accept_func_type`, or `post_func_type`. Do not use a generic `function_type`.

```cpp
template <typename DynamicBuffer>
class message
{
public:
    typedef DynamicBuffer dynamic_buffer_type;

public:
    dynamic_buffer_type& body_container();

private:
    dynamic_buffer_type body_container_;
};
```

Use the same pattern for every template parameter, including nested class templates. Function templates use their type parameters directly; no typedef is required.

## Colons

There is a space before `:` in `case`/`default` labels, inheritance lists, and constructor initializer lists. There is a space or a newline after it.

```cpp
class derived :
    public base
{
public:
    derived() : member_(0) {}

    void operator()(int value)
    {
        switch ( value ) {
            case 1 : {
                break;
            }
            default : {
                break;
            }
        }
    }
};
```

## Return values

Do not return large objects by value: containers (`std::vector`, `std::map`, and similar), message/frame objects, and other large owning types. Use an output parameter (non-const reference) instead. This also covers factory functions.

Small value types may be returned by value, including `std::string`, endpoints, buffer views, and similar small handles or structs.

```cpp
// Do not
std::vector<std::string> split(const std::string& value);

// Do
void split(const std::string& value, std::vector<std::string>& parts);
```

Allowed:

- Returning small value types: `bool`, enums, `std::size_t`, `lcy::system::error_code`, `std::string`, endpoints, buffer views, and similar small handles or structs.
- Returning a `const` reference to state already stored in the object, such as `get_target()` or `get_payload()`.
- Returning a pointer or iterator.

## Error handling

- `lcy::system::error_code` is the primary error channel, matching `lcy/bytra/http`.
- Synchronous stream operations get an error_code overload plus a throwing overload.
- Asynchronous operations take a callback template, matching `lcy/asio` and `lcy/bytra/http`.
- Error enums use the `XX` macro map pattern and a dedicated `detail/*_category`.

## Tests

- Standalone executables with `main()` and assertion helpers, registered in `tests/CMakeLists.txt`.
- Test public behavior at the pre-agreed seams; do not test private helpers directly.
