"""Throwaway: "qelectrotech --mcp" on a real Windows and Mac. check.py <program> <examples>"""
import json, os, shutil, subprocess, sys, tempfile, threading, time
B, X = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
NT, MAC = os.name == "nt", sys.platform == "darwin"
fail = 0
def say(ok, what, more=""):
    global fail
    fail += ok is False
    print({True: "pass", False: "FAIL", None: "note"}[ok], what, ascii(more) if more != "" else "", flush=True)
def programs():
    if NT:
        out = subprocess.run(["wmic", "process", "where", "name like 'qelectrotech%'", "get", "commandline"], capture_output=True, text=True).stdout if shutil.which("wmic") else \
              subprocess.run(["powershell", "-NoProfile", "-Command", "Get-CimInstance Win32_Process -Filter \"name like 'qelectrotech%'\" | % { $_.CommandLine }"], capture_output=True, text=True).stdout
    else:
        out = subprocess.run(["ps", "axo", "args"], capture_output=True, text=True).stdout
    return [l.strip() for l in out.splitlines() if "--mcp" in l and "qelectrotech" in l.lower() and "check.py" not in l]
class Client:
    def __init__(s, ws, **e):
        env = dict(os.environ, QET_ENABLE_SCRIPTING="1", QET_MCP_WORKSPACE=ws, **e)
        s.err = open(os.path.join(tempfile.gettempdir(), "mcp-stderr.txt"), "w+b")
        s.p = subprocess.Popen([B, "--mcp"], cwd=ws, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=s.err, env=env)
        s.n = 0
    def rpc(s, m, **p):
        s.n += 1; t = time.time()
        timer = threading.Timer(240, s.p.kill); timer.start()
        s.p.stdin.write((json.dumps({"jsonrpc": "2.0", "id": s.n, "method": m, "params": p}, ensure_ascii=False) + "\n").encode()); s.p.stdin.flush()
        s.raw = s.p.stdout.readline(); timer.cancel()
        if not s.raw:
            s.err.seek(0); raise SystemExit("FAIL server ended: %s %s" % (s.p.poll(), ascii(s.err.read()[-2000:])))
        return json.loads(s.raw), time.time() - t
    def call(s, tool, **a):
        r, t = s.rpc("tools/call", name=tool, arguments=a)
        text = r["result"]["content"][0]["text"]
        try: return json.loads(text), t
        except ValueError: return {"ok": False, "refused": text}, t
N = "SELECT COUNT(*) AS n FROM element_nomenclature_view"
top = os.path.realpath(tempfile.mkdtemp()); ws = os.path.join(top, "ws"); other = os.path.join(top, "ws-other")
os.makedirs(os.path.join(ws, "elements")); os.makedirs(os.path.join(ws, "titleblocks")); os.mkdir(other)
for f in ("industrial.qet", "741.qet"): shutil.copy(os.path.join(X, f), ws)
shutil.copy(os.path.join(X, "741.qet"), os.path.join(other, "secret.qet"))
name = "Sch\u00e9ma \u0141\u03a9.qet"; shutil.copy(os.path.join(X, "741.qet"), os.path.join(ws, name))
c = Client(ws)
r, t = c.rpc("initialize", protocolVersion="2025-06-18")
say(r["result"]["serverInfo"]["name"] == "qelectrotech", "answers a client", "%.2fs" % t)
say(not c.raw.endswith(b"\r\n"), "lines end as they should")
r, t = c.rpc("tools/list"); say(len(r["result"]["tools"]) == 18, "18 tools")
r, t = c.call("qet_about"); say("server" in r, "about", r.get("server"))
r, t = c.call("qet_query", project="industrial.qet", sql=N); say(r.get("rows") == [{"n": 395}], "query", ("%.2fs" % t, r))
say(None, "programs while it works:", programs())
say(not any(os.path.join(ws, "elements").lower().replace("\\", "/") in l.lower().replace("\\", "/") for l in programs()), "the project's own elements folder is not the collection")
if MAC:
    o = subprocess.run(["lsappinfo", "list"], capture_output=True, text=True).stdout.lower()
    say("qelectrotech" not in o, "no icon in the Dock")
r, t = c.call("qet_query", project=os.path.join(ws, "industrial.qet"), sql=N); say(r.get("rows") == [{"n": 395}] and t < 0.5, "query again", "%.3fs" % t)
r, t = c.call("qet_query", project=name, sql="SELECT '\u00e9\u0141\u03a9' AS x"); say(r.get("rows") == [{"x": "\u00e9\u0141\u03a9"}], "accents in names and text", r)
for fmt in ("pdf", "png", "svg", "dxf", "bom", "info"):
    out = os.path.join(ws, "out", "sheet." + fmt) if fmt in ("png", "svg", "dxf") else os.path.join(ws, "\u0141 out." + fmt)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    r, t = c.call("qet_export", project=name, format=fmt, output=out)
    say(r.get("ok") is True, "export " + fmt, ("%.2fs" % t, r if r.get("ok") is not True else r.get("output_bytes")))
r, t = c.call("qet_export", project=name, format="bom", output=os.path.join(ws, "\u0141 out.bom")); say("already exists" in str(r), "nothing is overwritten unasked", r)
r, t = c.call("qet_query", project=os.path.join(other, "secret.qet")); say("outside the workspace" in str(r), "another folder is refused", r)
link = os.path.join(ws, "link")
if NT: subprocess.run(["cmd", "/c", "mklink", "/J", link.replace("/", "\\"), other.replace("/", "\\")], check=True, capture_output=True)
else: os.symlink(other, link)
for f in ("secret.qet",): r, t = c.call("qet_query", project=os.path.join(link, f)); say("outside the workspace" in str(r), "and through a link", r)
r, t = c.call("qet_export", project=name, format="bom", output=os.path.join(link, "new.csv")); say("outside the workspace" in str(r) and not os.path.exists(os.path.join(other, "new.csv")), "and for writing", r)
if NT and not os.path.exists("Q:\\"):
    subprocess.run(["subst", "Q:", ws.replace("/", "\\")], check=True)
    r, t = c.call("qet_query", project="Q:\\741.qet", sql=N); say(r.get("ok") is True, "a project on a mapped drive", r)
    subprocess.run(["subst", "Q:", "/D"])
if NT:
    short = subprocess.run(["cmd", "/c", "for", "%I", "in", "(" + ws.replace("/", "\\") + ")", "do", "@echo", "%~sI"], capture_output=True, text=True).stdout.strip()
    r, t = c.call("qet_query", project=os.path.join(short, "741.qet"), sql=N); say(r.get("ok") is True, "a short 8.3 name", (short, r))
r, t = c.call("qet_live_status"); say("electrotech" in str(r).lower(), "live mode says why it is not there", r)
endless = "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i+1 FROM n) SELECT COUNT(*) AS n FROM n"
r, t = c.call("qet_query", project="741.qet", sql=endless, timeout=3); say(r.get("timed_out") is True and t < 15, "an endless query is stopped", ("%.1fs" % t, r))
r, t = c.call("qet_query", project="741.qet", sql=N); say(r.get("ok") is True, "works again after it", "%.2fs" % t)
t = time.time(); c.p.stdin.close(); say(c.p.wait(20) == 0, "stops when the client goes", "%.2fs" % (time.time() - t))
c = Client(ws); c.call("qet_query", project="741.qet", sql=N); before = len(programs()); c.p.kill(); c.p.wait(); time.sleep(4); after = programs()
say(before == 2 and not after, "nothing is left running when the client is killed", (before, after))
sys.exit(fail > 0)
