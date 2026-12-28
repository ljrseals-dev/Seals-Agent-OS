# sourced by run.sh: hostile inputs must end with a message, never a memory error
d=$(mktemp -d); t=$d/x.myc
reject() { printf '%s' "$2" > "$t"; rc=0; out=$("$bin" -O1 "$t" 2>&1) || rc=$?
  if [ "$rc" = 1 ] && echo "$out" | grep -q "$1" && ! echo "$out" | grep -q Sanitizer; then echo "ok   limit: $1"
  else echo "FAIL limit: $1 (rc=$rc)"; fail=1; fi; }
rep() { awk -v s="$1" -v n="$2" 'BEGIN{for(i=0;i<n;i++)printf "%s",s}'; }
reject "nesting too deep" "int main(){ return $(rep '(' 100000)1; }"
reject "nesting too deep" "int main(){ $(rep '{' 100000) }"
reject "call depth limit" 'int f(){return f();} int main(){return f();}'
reject "too many arguments" "int main(){ return f($(rep '1,' 40)1); }"
reject "more than 256 registers" "int main(){ int x; x = 1; return x$(rep '+x' 400); }"
rm -rf "$d"
