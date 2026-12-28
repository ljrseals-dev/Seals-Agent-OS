#!/usr/bin/env python3
"""Shared local data with provenance and per-component read grants.
  add PATH...            import text files (nothing is readable until granted)
  grant|revoke WHO PATH  WHO is seals, ntk or voltron; PATH is a file or folder
  search WHO WORDS...    print matching passages WHO may read, as JSON
  list"""
import contextlib,hashlib,json,os,re,sqlite3,sys
DATA=os.environ.get("AGENTOS_DATA",os.path.expanduser("~/.seals-agentos"))
WHO=("seals","ntk","voltron"); LIMIT=5_000_000; CHUNK=1200

@contextlib.contextmanager
def db():
    os.makedirs(DATA,exist_ok=True)
    c=sqlite3.connect(os.path.join(DATA,"data.db"),timeout=30)
    try:
        c.executescript("""create table if not exists source(path text primary key, sha text not null);
          create table if not exists grants(who text, path text, unique(who,path));
          create virtual table if not exists chunk using fts5(sha unindexed, n unindexed, text);""")
        with c: yield c
    finally: c.close()

def files(path):
    if os.path.isdir(path) and not os.path.islink(path):
        for root,dirs,names in os.walk(path):
            dirs[:]=sorted(d for d in dirs if d!=".git")
            for n in sorted(names): yield os.path.join(root,n)
    else: yield path

def add(paths,log):
    report={"added":[],"duplicate_content":[],"skipped":[]}
    with db() as c:
        for top in paths:
            for f in files(os.path.abspath(top)):
                try:
                    if os.path.islink(f): raise ValueError("symbolic link")
                    if not os.path.isfile(f): raise ValueError("not a regular file")
                    if os.path.getsize(f)>LIMIT: raise ValueError("over 5 MB")
                    with open(f,"rb") as h: raw=h.read()
                    if b"\0" in raw: raise ValueError("binary")
                    text=raw.decode("utf-8")
                    if not text.strip(): raise ValueError("empty")
                except (OSError,ValueError) as e:
                    report["skipped"].append([f,"not UTF-8" if isinstance(e,UnicodeError) else str(e)]); continue
                sha=hashlib.sha256(raw).hexdigest()
                known=c.execute("select 1 from chunk where sha=? limit 1",(sha,)).fetchone()
                c.execute("insert or replace into source values(?,?)",(f,sha))
                if known: report["duplicate_content"].append(f); continue
                for n,i in enumerate(range(0,len(text),CHUNK)):
                    c.execute("insert into chunk values(?,?,?)",(sha,n,text[i:i+CHUNK]))
                report["added"].append(f)
        c.execute("delete from chunk where sha not in (select sha from source)")
    log("data",f"add added={len(report['added'])} duplicate={len(report['duplicate_content'])} skipped={len(report['skipped'])}")
    return report

def change(verb,who,path,log):
    if who not in WHO: raise ValueError("WHO must be one of "+", ".join(WHO))
    path=os.path.abspath(path)
    log("data",f"{verb} {who} {path}")   # recorded before access changes
    with db() as c:
        if verb=="grant": c.execute("insert or ignore into grants values(?,?)",(who,path))
        else:
            c.execute("delete from grants where who=? and (path=? or substr(path,1,?)=?)",(who,path,len(path)+1,path+os.sep))
    return allowed(who)

def allowed(who):
    with db() as c:
        g=[r[0] for r in c.execute("select path from grants where who=?",(who,))]
        return {p:s for p,s in c.execute("select path,sha from source") if any(p==x or p.startswith(x.rstrip(os.sep)+os.sep) for x in g)}

def search(who,query,log,budget=4000):
    """Return (passages, number of further matches left out)."""
    ok=allowed(who); words=list(dict.fromkeys(re.findall(r"\w{3,}",query.lower())))[:20]
    if not ok or not words: return [],0
    by_sha={}
    for p,s in sorted(ok.items()): by_sha.setdefault(s,[]).append(p)
    with db() as c:
        marks=",".join("?"*len(by_sha))
        rows=c.execute(f"select sha,n,text from chunk where chunk match ? and sha in ({marks}) order by rank",
                       (" OR ".join(f'"{w}"' for w in words),*by_sha)).fetchall()
    out=[];used=0
    for sha,n,text in rows:
        if used+len(text)<=budget:
            out.append({"sources":by_sha[sha],"sha256":sha,"part":n,"text":text}); used+=len(text)
    if out: log("data",f"read {who} "+",".join(f"{h['sha256'][:12]}:{h['part']}" for h in out))
    return out,len(rows)-len(out)

if __name__=="__main__":
    from agentos import log
    a=sys.argv[1:]
    if len(a)>1 and a[0]=="add": print(json.dumps(add(a[1:],log),indent=2))
    elif len(a)==3 and a[0] in("grant","revoke"): print(json.dumps(sorted(change(a[0],a[1],a[2],log)),indent=2))
    elif len(a)>2 and a[0]=="search" and a[1] in WHO:
        hits,left=search(a[1]," ".join(a[2:]),log); print(json.dumps({"passages":hits,"left_out":left},indent=2))
    elif a==["list"]:
        with db() as c: print(json.dumps({"sources":c.execute("select path,sha from source").fetchall(),"grants":c.execute("select who,path from grants").fetchall()},indent=2))
    else: raise SystemExit(__doc__)
