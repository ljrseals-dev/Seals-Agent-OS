import json,os,tempfile,threading
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
seen=[]
class Fake(BaseHTTPRequestHandler):
    def log_message(self,*a): pass
    def do_POST(self):
        seen.append(self.rfile.read(int(self.headers["Content-Length"])).decode());self.send_response(200);self.end_headers()
        self.wfile.write(b'{"choices":[{"message":{"content":"print(1)"}}]}')
f=ThreadingHTTPServer(("127.0.0.1",0),Fake);threading.Thread(target=f.serve_forever,daemon=True).start()
os.environ.update(AGENTOS_DATA=tempfile.mkdtemp(),MODEL_URL=f"http://127.0.0.1:{f.server_port}")
import agentos as A, datastore as D
d=tempfile.mkdtemp()
def put(name,data):
    p=os.path.join(d,name);os.makedirs(os.path.dirname(p),exist_ok=True);open(p,"wb").write(data);return p
put("open/a.md",b"filler "*500+b"the zebra setting is 42");put("open/copy.md",b"filler "*500+b"the zebra setting is 42")
put("closed/b.md",b"zebra secret 99");put("open/bin",b"\0\1")
r=D.add([d],A.log)
assert len(r["added"])==2 and len(r["duplicate_content"])==1 and len(r["skipped"])==1,r
assert D.search("seals","zebra",A.log)==([],0)                      # nothing without a grant
D.change("grant","seals",os.path.join(d,"open"),A.log)
A.generate("what is the zebra setting","reasoning",4096)
assert "setting is 42" in seen[-1] and "secret 99" not in seen[-1]   # end of file arrives, closed stays closed
assert "copy.md" in A.TASK["note"]
assert D.search("ntk","zebra",A.log)==([],0)                        # grants are per component
D.change("revoke","seals",d,A.log);A.generate("zebra setting","reasoning",4096);assert "setting is 42" not in seen[-1]
assert A.verify()
print("data store tests passed")
