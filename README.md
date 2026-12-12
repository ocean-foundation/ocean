# Ocean programming language compiler

`ocean` is the self-hosted compiler for [Ocean](https://ocean-lang.dev), a systems language based on a go-inspired syntax and package system, minimal runtime, and no GC.
Ocean's core design principle is a contract between the programmer and the compiler: use the built-in datatypes, (strings, dynamic arrays, etc.) and you won't leak memory.
However, the compiler gives the programmer full control and if the programmer takes full control and uses unsafe constructs (like raw heap pointers) then memory safety is on them.

Because of this, Ocean gives you the control and speed of C with the syntax, tooling, and builtins of a modern language.

Learn more at [ocean-lang.dev](https://ocean-lang.dev) and learn about how to contribute at [ocean-lang.dev/docs/contribute/compiler/](https://ocean-lang.dev/docs/contribute/compiler/).

Download and install Ocean by visiting the [downloads page](https://ocean-lang.dev/download/), downloading directly at `https://ocean-lang.dev/download/<cpu_arch>-<os>` (like x86_64-linux),
or downloading and installing the Ocean compiler and stdlib yourself by following the instructions at [ocean-lang.dev/docs/getting-started](https://ocean-lang.dev/docs/getting-started/).

## Contributing

Follow [Conventional Commits 1.0.0](https://www.conventionalcommits.org/en/v1.0.0/) for every commit.

Use separate commits for each change rather than bundling a lot of changes in one commit. This keeps the commit history clean and readable, and helps to make the commit messages more useful as the message only describes one change rather than multiple.

Read about the repository layout and more at [ocean-lang.dev/docs/contribute/compiler](https://ocean-lang.dev/docs/contribute/compiler).

## Examples
Note: before running an Ocean program, you need an ocean.mod file in your directory next to your source files. Run `ocean mod init` to create one.

### Example 1: Print "Hello, World!"
Print with the function `Println` from the `io` standard library package.
To import something from the standard library, you only need the package's name, no module name preceding it.
```ocean
package main;

import "io";

func main() {
    io.Println("Hello, World!");
}
```
### Example 2: Use variables
To declare a variable, write `name: type;`. To assign, use `name = value;`. If you're declaring and assigning a variable in the same statement there are two forms:
`name: type = value;` this form is explicit, however verbose. Because of this, Ocean also offers `name := value` which infers the type. If you explicitly define the type,
your value can sometimes be automatically converted into the required type. For example, 2 becomes 2.0.
```ocean
package main;

func main() {
    x: int;
    x = 2;
    y: float = 2; // 2 gets automatically converted to 2.0
    z := 5; // z is an int
    x++; // x is now 3
}
```


### Example 3: Declare and call functions
In Ocean, you declare a function with `func` followed by the function name, arguments, return type(s), and then the function body.
Functions don't need to be in order: you can call functions from anywhere in the same package (any .oc files in the directory).
Functions need explicit argument and return types. For functions that return nothing, omit the return types (like `main()`).
Arguments and return values are ordered `name type`, not `type name` like in C.
If a function has a return type but omits the `return` statement, the default value of that type is returned (eg. 0 for int) and a compile-time warning is emitted.
```ocean
package main;

import "io";

func main() {
    io.Println(a()); // 8
}

func a() int {
    return b() + b();
}

func b() int {
    return c(1) + c(1);
}

func c(x int) int {
    return 2 * x;
}
```

### Example 4: Use `for` loops
Ocean only has one loop keyword: `for`. However, `for` is versatile as it can take many forms:
```ocean
package main;

import "io";

func main() {
    // equivalent to a C `for` loop
    for (i := 0; i < 4; i++) {
        io.Println(i); // 0, 1, 2, 3
    }

    // equivalent to a C `while` loop
    x := 0;
    for (x < 10) {
        io.Println(x);
        x++;
    }

    // the defer means that the condition is only executed after the first run.
    // this is equivalent to a C `do-while` loop, except that y has to be declared before the loop
    y := 0;
    for (defer y > 0) {
        y++; // this would run forever without the break, since y is always >0 after the first run
        break;
    }

    // this has no direct equivalent in C. it is esentially a do-for: a do-while with an initializer
    // and increment statement in the loop header.
    for (z := 5; defer z > 5; z++) io.Println(z); // this will print increasing numbers until you quit the program, starting with 5
}
```

For more examples and documentation, check out [ocean-lang.dev/docs/](https://ocean-lang.dev/docs/).
