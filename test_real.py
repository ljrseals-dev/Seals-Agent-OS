"""Real sandbox, real compiler, fake model. Exit 77 means it could not be run here."""
import json,os,shutil,sys,tempfile,threading
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
if not shutil.which("bwrap"): print("bubblewrap is not installed"); sys.exit(77)
reply=[""]
class Fake(BaseHTTPRequestHandler):
    def log_message(self,*a): pass
    def do_POST(self):
        self.rfile.read(int(self.headers["Content-Length"]));self.send_response(200);self.end_headers()
        self.wfile.write(json.dumps({"choices":[{"message":{"content":f"```\n{reply[0]}\n```"}}]}).encode())
f=ThreadingHTTPServer(("127.0.0.1",0),Fake);threading.Thread(target=f.serve_forever,daemon=True).start()
os.environ.update(AGENTOS_DATA=tempfile.mkdtemp(),MODEL_URL=f"http://127.0.0.1:{f.server_port}")
import agentos as A, canary
passed,message=canary.run(A.sandbox,A.DATA); assert passed,message
def run(goal,code):
    reply[0]=code; A.generate(goal,"reasoning",4096); assert A.TASK["state"]=="pending",A.TASK["note"]
    A.act("approve",{"sha":A.TASK["sha"]}); return A.TASK["note"]
assert run("x","print(6*7)").startswith("exit 0\n42")
assert run("x",f"import socket\nsocket.create_connection(('127.0.0.1',{f.server_port}),2)").startswith("exit 1")
assert run("myc: x","int main(void){ print(6*7); return 0; }").startswith("exit 0\n42")
assert A.verify(); print("real sandbox tests passed")
