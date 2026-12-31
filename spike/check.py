"""Throwaway: the --mcp prototype on a real Windows and Mac. check.py <program> <examples>"""
import json, os, re, shutil, subprocess, sys, tempfile, time
B, X = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
fail = 0
def say(ok, what, more=""):
    global fail
    fail += ok is False
    print({True: "pass", False: "FAIL", None: "note"}[ok], what, more, flush=True)
class C:
    def __init__(s, **e):
        s.p = subprocess.Popen([B, "--mcp"], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                               stderr=subprocess.PIPE, env=dict(os.environ, QET_ENABLE_SCRIPTING="1", QET_SPIKE_KEEP="3", **e)); s.n = 0
    def rpc(s, m, **p):
        s.n += 1; t = time.time()
        s.p.stdin.write((json.dumps({"jsonrpc": "2.0", "id": s.n, "method": m, "params": p}, ensure_ascii=False) + "\n").encode()); s.p.stdin.flush()
        s.raw = s.p.stdout.readline()
        if not s.raw: raise SystemExit("server ended: %s %s" % (s.p.poll(), s.p.stderr.read()[-2000:]))
        return json.loads(s.raw), time.time() - t
    def call(s, **a):
        r, t = s.rpc("tools/call", name="qet_spike", arguments=a)
        return json.loads(r["result"]["content"][0]["text"]), t
Q = "qet.log(JSON.stringify(qet.query('SELECT COUNT(*) AS n FROM element_nomenclature_view')))"
def dock():
    if sys.platform != "darwin": return None
    out = subprocess.run(["lsappinfo", "list"], capture_output=True, text=True).stdout
    return [re.sub(r"\s+", " ", b)[:300] for b in re.split(r"\n(?=\s*\d+\) )", out) if "electrotech" in b.lower()]
for platform in ([None, "offscreen"] if sys.platform == "darwin" else [None] if os.name == "nt" else ["offscreen"]):
    print("== platform", platform or "default")
    c = C(**({"QT_QPA_PLATFORM": platform} if platform else {}))
    r, t = c.rpc("initialize", protocolVersion="2025-06-18")
    say(r["result"]["serverInfo"]["name"] == "qet-native-spike", "answers a client", "%.2fs" % t)
    say(not c.raw.endswith(b"\r\n"), "lines end as they should")
    r, t1 = c.call(path=os.path.join(X, "industrial.qet"), script=Q)
    say(r["log"] == ['[{"n":395}]'], "query", "first %.2fs %s" % (t1, r))
    r, t2 = c.call(path=os.path.join(X, "industrial.qet"), script=Q)
    say(r.get("cached") is True and r["log"] == ['[{"n":395}]'], "query again", "%.3fs" % t2)
    with tempfile.TemporaryDirectory() as d:
        f = os.path.join(d, "Sch\u00e9ma \u0141\u03a9.qet"); shutil.copy(os.path.join(X, "741.qet"), f)
        r, t = c.call(path=f, script="qet.log('\u00e9\u0141\u03a9 ' + qet.folioCount())")
        say(r["log"] == ["\u00e9\u0141\u03a9 1"], "accents in names and text", ascii(r))
        if dock() is not None: say(None, "Mac programs registered while it works:", dock())
        r, t = c.call(op="crash"); say("unexpectedly" in r["error"], "a crash is reported", "%.2fs" % t)
        r, t = c.call(path=os.path.join(X, "741.qet"), script=Q); say(r.get("worker_starts") == 2 and not r["error"], "works again after it", "%.2fs" % t)
        r, t = c.call(op="hang", timeout_ms=2000); say(r["error"] == "timed out", "a hang is stopped", "%.2fs" % t)
        r, t = c.call(path=os.path.join(X, "741.qet"), script=Q); say(not r["error"], "works again after it")
    if os.name == "nt":
        new = B + ".new"; shutil.copy(B, new)
        try: os.replace(new, B); say(None, "program file can be overwritten while connected: yes")
        except OSError as e: say(None, "program file can be overwritten while connected: no", e); os.remove(new)
        try: os.rename(B, B + ".old"); os.rename(B + ".old", B); say(None, "it can be renamed while connected: yes")
        except OSError as e: say(None, "it can be renamed while connected: no", e)
    t = time.time(); c.p.stdin.close(); say(c.p.wait(20) == 0, "stops when the client goes", "%.2fs" % (time.time() - t))
def left():
    if os.name == "nt":
        return subprocess.run(["tasklist"], capture_output=True, text=True).stdout.lower().count("qelectrotech.exe")
    return sum("--mcp-worker" in l and B in l for l in subprocess.run(["ps", "axo", "args"], capture_output=True, text=True).stdout.splitlines())
c = C(**({} if os.name == "nt" or sys.platform == "darwin" else {"QT_QPA_PLATFORM": "offscreen"}))
c.call(path=os.path.join(X, "741.qet"), script=Q); before = left(); c.p.kill(); c.p.wait(); time.sleep(3)
say(before > 0 and left() == 0, "nothing is left running when the client is killed", "%d before, %d after" % (before, left()))
sys.exit(fail > 0)
