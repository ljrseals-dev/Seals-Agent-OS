"""Drives the terminal view in a pseudo-terminal against a fake model."""
import json,os,pty,select,tempfile,threading,time,fcntl,termios,struct,sys
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
CODE="".join(f"x{i} = {i}\n" for i in range(40))+"print('end')  # \x1b[2J\u202e"
class Fake(BaseHTTPRequestHandler):
    def log_message(self,*a): pass
    def do_POST(self):
        self.rfile.read(int(self.headers["Content-Length"]));self.send_response(200);self.end_headers()
        self.wfile.write(json.dumps({"choices":[{"message":{"content":f"```python\n{CODE}\n```"}}]}).encode())
f=ThreadingHTTPServer(("127.0.0.1",0),Fake);threading.Thread(target=f.serve_forever,daemon=True).start()
os.environ.update(AGENTOS_DATA=tempfile.mkdtemp(),MODEL_URL=f"http://127.0.0.1:{f.server_port}",PORT="8797",TERM="xterm")
import agentos as A, tui
assert "\x1b" not in tui.visible(CODE) and "\u202e" not in tui.visible(CODE)
pid,fd=pty.fork()
if pid==0: os.execv(sys.executable,[sys.executable,"tui.py"]) if not time.sleep(1) else None
fcntl.ioctl(fd,termios.TIOCSWINSZ,struct.pack("HHHH",20,90,0,0))
s=ThreadingHTTPServer(("127.0.0.1",8797),A.H);threading.Thread(target=s.serve_forever,daemon=True).start()
def press(keys,wait=1.0):
    os.write(fd,keys);end=time.time()+wait
    while time.time()<end:
        if select.select([fd],[],[],0.1)[0]:
            try: os.read(fd,65536)
            except OSError: return
def events(): return [r["event"] for r in A.records()]
press(b"",2.5); press(b"n"); press(b"count\n",2)
assert A.TASK["state"]=="pending",A.TASK
press(b"a"); assert "approval" not in events(),"approved without reading"
for _ in range(60): press(b"j",0.05)
press(b"",1); press(b"a",2)
assert "approval" in events(),events()
press(b"q")
print("terminal view test passed; run result:",A.TASK["state"])
