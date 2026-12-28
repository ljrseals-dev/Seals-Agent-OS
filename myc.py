"""Mymodular (C subset) support. The compiler only ever runs inside the sandbox."""
import os
BINARY=os.path.join(os.path.dirname(os.path.abspath(__file__)),"mymodular","mymodular")
INSIDE="/mymodular"   # where the sandbox mounts the binary
PROMPT=("Reply with one program in a code block, in a small C subset: int only, functions, int arrays, "
        "if/else, while, for, return, and print(x). No #include, pointers, strings or structs. Define int main(void).")
def program(source,check_only=False):
    """Python text for the sandbox: write the source, then run the compiler on it."""
    flags=["-O1","--verify-each"]+(["--emit-ir"] if check_only else [])
    return ("import subprocess,sys\n"
            f"open('/tmp/p.myc','w').write({source!r})\n"
            f"sys.exit(subprocess.run([{INSIDE!r},*{flags!r},'/tmp/p.myc']).returncode)\n")
