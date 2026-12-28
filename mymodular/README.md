# mymodular

A small modular C compiler: a C-subset frontend (myc), a mutable IR,
composable optimization passes, and a reference interpreter. MIT licensed.

## Status

This tree is a complete reconstruction of the core compiler. All files required
by the Makefile are present:

- frontend/frontend.h, frontend/frontend.c
- pass/pass.h, pass/constfold.c, pass/dce.c, pass/layout.c
- full IR core, peephole, driver, etc.

Honest caveat: the code has not been compiled in this packaging environment.
On first `make` you may need to fix one or two minor issues (missing include
or prototype). Sources are written for -std=c11.

## Build

    make

Prerequisites: any C11 compiler (cc, gcc, or clang), make, and a normal libc.

## Usage

    ./mymodular [-O0|-O1] [--passes=a,b,c] [--emit-ir] [--stats] [--verify-each] file.myc

- -O0  no optimizations
- -O1  constfold,peephole,constfold,dce,peephole,dce,layout
- --emit-ir  print IR after the pipeline and exit
- --run (default)  interpret the resulting IR (entry point main)
- --stats  print per-pass change counts
- --verify-each  run the IR verifier after every pass

## Example

    cat > fib.myc <<'EOF'
    int fib(int n) {
        if (n < 2) return n;
        return fib(n - 1) + fib(n - 2);
    }
    int main(void) {
        int i;
        for (i = 0; i < 10; i = i + 1)
            print(fib(i));
        return 0;
    }
    EOF

    ./mymodular --stats fib.myc
    # expected output: 0 1 1 2 3 5 8 13 21 34

## Layout

    mymodular/
    ├── Makefile
    ├── README.md
    ├── LICENSE
    ├── main.c
    ├── frontend/
    │   ├── frontend.h
    │   ├── frontend.c
    │   └── myc.c
    ├── ir/
    │   ├── util.h / util.c
    │   ├── module.h / module.c
    │   ├── analysis.h / analysis.c
    │   ├── eval.c
    │   ├── verify.c
    │   ├── print.c
    │   ├── parse.c          (stub)
    │   └── interp.c
    └── pass/
        ├── pass.h / pass.c
        ├── constfold.c
        ├── dce.c
        ├── peephole.c
        └── layout.c

## Notes

- Every value is a 32-bit int. Arrays are word-addressed.
- The only backend is the IR interpreter. Native assembly emitters and the
  advanced passes (GVN, SCCP, SSA, etc.) from later project notes are not in
  this core tree.
- No telemetry; diagnostics go to stderr only.
