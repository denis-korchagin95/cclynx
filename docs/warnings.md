# Warnings

## List

### unused-variable

**Message:** "unused variable '\<name\>'"

**Trigger:** A local variable is declared but never read.

**Category:** unused

### unused-parameter

**Message:** "unused parameter '\<name\>'"

**Trigger:** A function parameter is never read in the function body.

**Category:** unused

### empty-compound-statement

**Message:** "empty compound statement"

**Trigger:** A compound statement (block) `{ }` contains no statements.

**Category:** empty-body

### empty-if-body

**Message:** "empty if body"

**Trigger:** The if branch is an empty statement or empty compound.

**Category:** empty-body

### empty-else-body

**Message:** "empty else body"

**Trigger:** The else branch is an empty statement or empty compound.

**Category:** empty-body

### empty-while-body

**Message:** "empty while body"

**Trigger:** The while loop body is an empty statement or empty compound.

**Category:** empty-body

### empty-function-body

**Message:** "function '\<name\>' has empty body"

**Trigger:** A non-void function body contains no statements.

**Category:** empty-body

### missing-return

**Message:** "function '\<name\>' missing return statement"

**Trigger:** A non-void function does not always return a value.

**Category:** missing

### unspecified-parameters

**Message:** "function '\<name\>' has unspecified parameters, consider using '\<name\>(void)' or adding parameter types"

**Trigger:** Calling a function declared with empty parentheses `()` with arguments.

**Category:** (none)

### sign-conversion

**Message:** "implicit conversion changes signedness from '\<type\>' to '\<type\>', use an explicit cast"

**Trigger:** Implicit cast inserted between signed and unsigned in assignments, returns, or function arguments, or in arithmetic when the usual arithmetic conversions turn a possibly negative signed operand into an unsigned type (`unsigned long + int`). No warning when an unsigned value is converted to a wider signed type, which keeps its value (`long b; b = u;` for `unsigned int u`, `unsigned int + long`). Only conversions between types of the same kind are checked: `char` types with each other, `int` and `long` types with each other.

**Category:** signedness

### sign-compare

**Message:** "implicit conversion changes signedness from '\<type\>' to '\<type\>', use an explicit cast"

**Trigger:** Comparison where the usual arithmetic conversions turn a possibly negative signed operand into an unsigned type (`unsigned int < int`, `unsigned long < int`). No warning for `unsigned int < long`.

**Category:** signedness

### redundant-logical-not

**Message:** "redundant logical negation (more than 2 chained '!' operators)"

**Trigger:** Three or more chained logical-not operators (e.g. `!!!x`). Single `!` (logical not) and double `!!` (boolean cast) are accepted.

**Category:** redundant

### constant-conversion

**Message:** "implicit conversion from '\<type\>' to '\<type\>' changes value from \<value\> to \<value\>"

**Trigger:** An integer constant (optionally negated) is implicitly converted to a narrower type in an assignment, a `return` or a call argument, and its value changes (e.g. `char c; c = 300;` becomes `44`). No warning is given when the value fits the target width with the signedness of the source type, so only its sign interpretation changes (e.g. `-1` to `unsigned char`, `255u` to `signed char`), and for explicit casts.

**Category:** (none)

### empty-translation-unit

**Message:** "ISO C requires a translation unit to contain at least one declaration"

**Trigger:** The file contains no tokens: it is empty or holds only comments and whitespace. The output is a `.text` section with a single `nop`.

**Category:** empty-body (suppressed by default in tolerant mode, enabled by -Wall)

## Warning Modes

### Default behavior

  Tolerant mode is active by default. All warnings are enabled except those
  in the tolerant suppression list (signedness, redundant, empty-translation-unit).
  This means correct C code compiles cleanly without noise.

### --no-warnings

  Suppress all warnings.

### -Wall

  Enable literally all warnings, overriding tolerant mode.
  This includes any other warnings that tolerant mode would normally suppress.

### -Wno-\<name\>

  Disable a specific warning by name or an entire category by category name.
  Can be combined with -Wall.
  
  Examples:

  ```text
    -Wall -Wno-unused-variable      (all warnings except unused variables)
    -Wno-empty-if-body              (default + disable empty if body)
    -Wno-missing-return             (default + disable missing return)
    -Wno-empty-body                 (default + disable all empty-body warnings)
    -Wall -Wno-unused               (all warnings except unused category)
  ```

### -Wtolerant

  Explicit tolerant mode (same as default).

### Precedence (left to right)

  Flags are processed left to right. Later flags override earlier ones.
  
  Examples:

  ```text
    -Wall -Wno-unused-variable      -> all except unused-variable
    --no-warnings                   -> none
  ```

## Warning Categories

  **unused**           : unused-variable, unused-parameter (enabled by default)
  
  **missing**          : missing-return (enabled by default)
  
  **empty-body**       : empty-compound-statement, empty-if-body, empty-else-body, empty-while-body, empty-function-body (enabled by default), empty-translation-unit (suppressed by default in tolerant mode, enabled by -Wall)
  
  **signedness**       : sign-conversion, sign-compare (suppressed by default in tolerant mode, enabled by -Wall)
  
  **redundant**        : redundant-logical-not (suppressed by default in tolerant mode, enabled by -Wall)
