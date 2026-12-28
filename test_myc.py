"""Real compiler, fake model, unsandboxed stand-in for bubblewrap."""
import json,os,tempfile,threading
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
reply=[""]
class Fake(BaseHTTPRequestHandler):
    def log_message(self,*a): pass
    def do_POST(self):
        self.rfile.read(int(self.headers["Content-Length"]));self.send_response(200);self.end_headers()
        self.wfile.write(json.dumps({"choices":[{"message":{"content":f"```c\n{reply[0]}\n```"}}]}).encode())
f=ThreadingHTTPServer(("127.0.0.1",0),Fake);threading.Thread(target=f.serve_forever,daemon=True).start()
os.environ.update(AGENTOS_DATA=tempfile.mkdtemp(),MODEL_URL=f"http://127.0.0.1:{f.server_port}")
import agentos as A, myc
assert os.path.exists(myc.BINARY),"build it: make -C mymodular"
def fail(code): raise RuntimeError("no sandbox")
A.sandbox=fail; reply[0]="int main(void){ return 0; }"
A.generate("myc: x","reasoning",4096); assert A.TASK["state"]=="rejected"   # fails closed
myc.INSIDE=myc.BINARY; A.sandbox=A.canary.unsandboxed; A.sandbox_command=lambda:["stub"]; A.canary.run=lambda s,b:(True,"stub")
reply[0]="int main(void){ print(6*7); return 0; }"
A.generate("myc: multiply","reasoning",4096); assert A.TASK["state"]=="pending",A.TASK["note"]
A.act("approve",{"sha":A.TASK["sha"]}); assert A.TASK["note"].startswith("exit 0\n42"),A.TASK["note"]
reply[0]="int main(void){ return missing; }"
A.generate("myc: broken","reasoning",4096); assert A.TASK["state"]=="rejected"
assert A.verify(); print("compiler wiring tests passed")
