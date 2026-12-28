#!/usr/bin/env python3
"""update.py BASE_URL PUBLIC_KEY : fetch a signed update and stage it. Not a TUF client."""
import hashlib,json,os,subprocess,sys,tempfile,time,urllib.request
HERE=os.path.dirname(os.path.abspath(__file__))
DATA=os.environ.get("AGENTOS_DATA",os.path.expanduser("~/.seals-agentos"))
def fetch(base,name,path,limit):
    with urllib.request.urlopen(base.rstrip("/")+"/"+name,timeout=60) as r,open(path,"wb") as f:
        total=0
        for block in iter(lambda:r.read(1<<20),b""):
            total+=len(block)
            if total>limit: raise SystemExit(f"{name} is larger than allowed")
            f.write(block)
def slot(*args):
    p=subprocess.run([sys.executable,os.path.join(HERE,"slot.py"),*args],capture_output=True,text=True)
    if p.returncode: raise SystemExit(p.stderr.strip())
    return p.stdout.strip()
def read(name,default):
    try:
        with open(os.path.join(DATA,name)) as f: return json.load(f)
    except FileNotFoundError: return default
def main(base,key):
    os.makedirs(DATA,exist_ok=True)
    with tempfile.TemporaryDirectory(dir=DATA) as d:
        p=lambda n:os.path.join(d,n)
        for n in("manifest.json","manifest.json.sig"): fetch(base,n,p(n),65536)
        if subprocess.run(["openssl","pkeyutl","-verify","-pubin","-inkey",key,"-rawin","-in",p("manifest.json"),"-sigfile",p("manifest.json.sig")],capture_output=True).returncode:
            raise SystemExit("Manifest signature check failed.")
        with open(p("manifest.json")) as f: m=json.load(f)
        slot("show")   # records a finished commit before versions are compared
        if m["expires"]<time.time(): raise SystemExit("Manifest has expired.")
        if m["version"]<=read("version.json",0): raise SystemExit("Not newer than the committed version.")
        fetch(base,"image",p("image"),m["size"]); fetch(base,"image.sig",p("image.sig"),4096)
        h=hashlib.sha256()
        with open(p("image"),"rb") as f:   # works on Python older than 3.11
            for block in iter(lambda:f.read(1<<20),b""): h.update(block)
        data_hash=h.hexdigest()
        if data_hash!=m["sha256"]: raise SystemExit("Image does not match the manifest.")
        print(slot("stage",p("image"),p("image.sig"),key))
        with open(os.path.join(DATA,"pending.json"),"w") as f: json.dump({"version":m["version"],"sha256":data_hash},f)
if __name__=="__main__":
    if len(sys.argv)!=3: raise SystemExit(__doc__)
    main(*sys.argv[1:])
