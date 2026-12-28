#!/usr/bin/env python3
"""Terminal view for a running agentos.py. Use it on the same machine or over SSH.
n queue a goal · j/k scroll · a approve · r reject · x drop queued goals · q quit"""
import curses,json,os,textwrap,threading,unicodedata,urllib.request
URL=f"http://127.0.0.1:{int(os.environ.get('PORT','8765'))}"

def call(path,data=None):
    body=None if data is None else json.dumps(data).encode()
    with urllib.request.urlopen(urllib.request.Request(URL+path,body,{"X-AgentOS":"1"}),timeout=900) as r: return json.load(r)

def visible(s):
    """Model text is untrusted: show control and direction-override characters instead of obeying them."""
    s=s.replace("\t","    ")
    return "".join(c if c=="\n" or not unicodedata.category(c).startswith("C") else f"\\u{ord(c):04x}" for c in s)

def card(task,width):
    """All the lines a person must see before approving."""
    if not task.get("code"): return ["Nothing to review. Press n to queue a goal."]
    out=[]
    text=f"Goal: {task['goal']}\nGear: {task['gear']}   State: {task['state']}\n--- code ---\n{task['code']}\n--- note ---\n{task['note']}"
    for line in visible(text).split("\n"):
        out+=textwrap.wrap(line,width,drop_whitespace=False,replace_whitespace=False) or [""]
    return out

def main(win):
    curses.curs_set(0); win.timeout(300)
    state=call("/state"); queue=[]; busy=None; top=0; seen=None; msg=""
    def send(path,data):
        nonlocal state,busy,msg
        try: state=call(path,data); msg=state.get("error","")
        except Exception as e: msg=str(e)
        busy=None
    def start(path,data):
        nonlocal busy
        busy=path[1:]; threading.Thread(target=send,args=(path,data),daemon=True).start()
    while True:
        task=state.get("task",{})
        if not busy and queue and task.get("state")!="pending" and not msg:
            start("/generate",{"goal":queue.pop(0),"risk":"reasoning","budget":4096})
        h,w=win.getmaxyx(); win.erase()
        if h<8 or w<40:
            win.addnstr(0,0,"Make the window larger.",max(w-1,1))
        else:
            lines=card(task,w-2); room=h-4
            key_id=(task.get("sha"),w)
            if seen is None or seen[0]!=key_id: seen=[key_id,set()]; top=0
            top=max(0,min(top,len(lines)-room))
            seen[1].update(range(top,min(top+room,len(lines))))
            complete=len(seen[1])>=len(lines)
            head=f" Seals Agent Desktop  queue {len(queue)}  {'working: '+busy if busy else 'ready'}"
            win.addnstr(0,0,head.ljust(w-1),w-1,curses.A_REVERSE)
            for i,line in enumerate(lines[top:top+room]): win.addnstr(1+i,1,line,w-2)
            win.addnstr(h-3,0,visible(msg).replace("\n"," "),w-1,curses.A_BOLD)
            hint="n goal  j/k scroll  x clear queue  q quit"
            if task.get("state")=="pending":
                hint=("a approve  r reject  " if complete else "scroll to the end to approve  r reject  ")+hint
            win.addnstr(h-2,0,hint,w-1)
        win.refresh()
        k=win.getch()
        if k==ord("q"): return
        if h<8 or w<40 or k==-1: continue
        if k in(ord("j"),curses.KEY_DOWN): top+=1
        elif k in(ord("k"),curses.KEY_UP): top-=1
        elif k==ord("x"): queue.clear(); msg=""
        elif k==ord("n"):
            curses.echo(); win.timeout(-1); curses.curs_set(1)
            win.move(h-1,0); win.addstr("goal> ")
            goal=win.getstr(h-1,6,500).decode(errors="replace").strip()
            curses.noecho(); curses.curs_set(0); win.timeout(300); curses.flushinp()
            if goal: queue.append(goal); msg=""
        elif k in(ord("a"),ord("r")) and not busy and task.get("state")=="pending":
            if k==ord("a") and not complete: msg="Read the whole card first."
            else: start("/approve" if k==ord("a") else "/reject",{"sha":task["sha"]})

if __name__=="__main__":
    try: curses.wrapper(main)
    except OSError as e: raise SystemExit(f"Cannot reach agentos.py at {URL}: {e}")
