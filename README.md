# A compiler for a small Spanish-keyword language

A complete compiler front end that translates a small structured language into three-address code written in C, which then compiles with `gcc`. It is written in C with Flex and Bison.

The language has integers, reals, characters and booleans; `si`/`sino` (if/else), `mientras` (while), `evaluar` (switch) and `romper` (break); recursive and nested functions; and one- and two-dimensional arrays with element-wise operators and a matrix product (`**`). Types are strong: there are no implicit conversions.

## An example

This program reads a number and prints its factorial:

```
programa demo
{
  variables
    entero n, f;
  fin_variables

  f = 1;
  leer(n);
  mientras (n > 1)
  {
    f = f * n;
    n = n - 1;
  }
  mostrar(f);
}
```

The loop becomes labels, jumps and one operation per line. This is the generated C, without its comments:

```c
etiqueta1: ;
      int temp0 ;
      temp0= n > 1 ;
      if (!temp0) goto etiqueta2 ;
      {
         {
            int temp1 ;
            temp1= f * n ;
            f= temp1 ;
         }
         {
            int temp1 ;
            temp1= n - 1 ;
            n= temp1 ;
         }
      }
      goto etiqueta1 ;
etiqueta2: ;
```

## Build and run

You need `gcc`, `make`, `flex` and `bison`.

```sh
make all                                       # compiler + array library
make ejecutar F=ejemplos/factores_primos.txt   # translate, compile and run; try 360
make ejecutar F=ejemplos/control_y_tipos.txt   # input: 5 2.5 x
make ejecutar F=ejemplos/subprogramas.txt
make ejecutar F=ejemplos/arrays.txt
make prueba-biblioteca                         # tests for the array library
```

The generated C goes to `salida/`: `<program>.c` with the main program and `dec_fun` with every function.

## How it works

| Stage | File | What it does |
|---|---|---|
| Lexer | `lexico.l` | Turns text into tokens and reports lexical errors with their line |
| Parser | `Semantico.y` | Attribute grammar with error recovery, no conflicts |
| Symbol table | `TS.c` | Stack of scopes |
| Semantic checks | `GestSem.c` | Scope, types, array sizes, function arguments and return types |
| Code generation | `GenCod.c` | Temporaries, labels and jumps, functions |
| Runtime | `dec_dat.c` | Array operations, linked as a static library |

- **Expressions** become one operation per temporary: `b = a + c * 2` turns into `temp0 = c * 2; temp1 = a + temp0; b = temp1`.
- **Control flow** is translated with labels and `goto`, using a stack so that statements can be nested.
- **Nested functions** do not exist in C. They are lifted to the top level and receive, by reference, the variables of the functions that enclosed them, so an inner function can still modify them.
- **Errors do not stop at the first one**: the compiler recovers and keeps checking, and generates code only if the program is correct.

## Limitations

- Array indices are not checked at run time.
- If a function uses a variable from an enclosing function and is called from an inner block that declares another variable with the same name, the generated C sees the inner one.

The keywords, the messages and the comments in the source are in Spanish.

An example with its generated C is at [jugabe.dev](https://jugabe.dev/projects/compiler/).
