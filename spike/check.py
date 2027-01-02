"""Throwaway: "qelectrotech --mcp" on a real Windows and Mac. check.py <program> <examples>"""
import gzip, json, os, shutil, subprocess, sys, tempfile, threading, time
B, X = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
NT, MAC = os.name == "nt", sys.platform == "darwin"
fail = 0
os.environ["QET_MCP_ELEMENTS"] = os.path.join(os.path.dirname(X), "elements")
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
    def __init__(s, ws, command=None, **e):
        env = dict(os.environ, QET_ENABLE_SCRIPTING="1", QET_MCP_WORKSPACE=ws, **e)
        s.err = open(os.path.join(tempfile.gettempdir(), "mcp-stderr.txt"), "w+b")
        s.p = subprocess.Popen(command or [B, "--mcp"], cwd=ws, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=s.err, env=env)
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
r, t = c.rpc("tools/list"); say(len(r["result"]["tools"]) == 44, "44 tools")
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
# ------------------------------------------------ the other 26 tools
SRC = os.path.dirname(X); E = os.path.join(SRC, "elements")
w = lambda *p: os.path.join(ws, *p)
lib = w("lib"); coil = None
coil = os.path.join(E, *"10_electric/10_allpole/310_relays_contactors_contacts/01_coils/bobine_ka_a_remanence.elmt".split("/"))
shutil.copytree(os.path.dirname(coil), lib)
r, t = c.call("qet_project_new", output=w("n\u00e9w.qet"), title="\u00c9ssai", folios=2); say(r.get("ok") is True, "new project", ("%.2fs" % t, r.get("hint") or r.get("refused")))
sym = "common://" + os.path.relpath(coil, E).replace("\\", "/")
r, t = c.call("qet_edit", project=w("n\u00e9w.qet"), output=w("drawn \u0141.qet"), elements_dir=E, operations=[
    {"op": "add_element", "id": "a", "folio": 0, "path": sym, "x": 100, "y": 100}, {"op": "add_element", "id": "b", "folio": 0, "path": sym, "x": 303, "y": 104},
    {"op": "add_conductor", "folio": 0, "from": "$a", "from_terminal": 0, "to": "$b", "to_terminal": 0},
    {"op": "set_label", "folio": 0, "element": "$a", "label": "KM\u00e9"}, {"op": "add_text", "folio": 1, "text": "N\u00f6te", "x": 50, "y": 50}])
say(r.get("ok") is True, "edit with a collection", ("%.2fs" % t, {k: r.get(k) for k in ("ok", "hint", "refused", "stderr")}))
shutil.copy(w("drawn \u0141.qet"), w("drawn.qet")) if r.get("ok") else None
r, t = c.call("qet_edit", project="741.qet", output=w("741.qet"), overwrite=True, operations=[{"op": "add_folio"}]); say("must differ" in str(r), "no edit in place", r)
r, t = c.call("qet_script_test", project="741.qet", source="qet.addText(0, '\u00e9\u0141', 5, 5); qet.log('hi \u0141');"); say(r.get("ok") is True and "hi \u0141" in str(r.get("log")), "script test", (r.get("errors"), r.get("log")))
os.makedirs(w("scripts"), exist_ok=True)
d = Client(ws, QET_MCP_SCRIPTS_DIR=w("scripts"))
src = "// ==QETScript==\n// @name N\u00e9\n// ==/QETScript==\nqet.log(1);\n"
r, t = d.call("qet_script_install", id="note", source=src); say(r.get("ok") is True, "script stored", r)
r, t = d.call("qet_script_read", id="note"); say(r.get("source") == src, "script read", r)
r, t = d.call("qet_script_remove", id="note"); say("removed" in r and not os.path.exists(w("scripts", "note.js")), "script removed", r)
d.p.stdin.close(); d.p.wait(20)
r, t = c.call("qet_element_search", directory=ws, query=""); say(0 < r.get("total_matches", 0) == r.get("indexed"), "symbols of the workspace", ("%.2fs" % t, r.get("indexed"), r.get("refused")))
here = r.get("indexed"); shutil.copy(coil, os.path.join(other, "private.elmt"))
r, t = c.call("qet_element_search", directory=ws, query="private"); say(r.get("indexed") == here and r.get("total_matches") == 0, "not those a folder link leads to", r)
r, t = c.call("qet_scan", directory=ws, tag="element", attribute="uuid"); say("secret" not in json.dumps(r.get("per_file")), "nor its projects", [f["file"] for f in r.get("per_file", [])] or r)
spec = open(os.path.join(SRC, "tools", "fluidsim_import", "test_fluidsim_import.py"), encoding="utf-8").read()
open(w("t.circ"), "wb").write(gzip.compress(spec.split('CIRCUIT = """', 1)[1].split('"""', 1)[0].encode()))
d = Client(ws, QET_FLUIDSIM_IMPORT=os.path.join(SRC, "tools", "fluidsim_import", "fluidsim_import.py"))
r, t = d.call("qet_fluidsim_import", circuit=w("t.circ"), output=w("fluid.qet")); say(r.get("ok") is True and r.get("parts") == 6, "FluidSIM import", ("%.1fs" % t, r))
d.p.stdin.close(); d.p.wait(20)
# ---- the same questions to the Python server
py = Client(ws, [sys.executable, os.path.join(SRC, "misc", "qet-mcp", "qet_mcp.py")], QET_BINARY=B)
def even(v):
    if isinstance(v, bool): return v
    if isinstance(v, (int, float)): return float(v)
    if isinstance(v, dict): return {k: even(x) for k, x in v.items() if k not in ("stdout", "stderr", "directory", "path", "prefix")}
    if isinstance(v, list): return sorted((even(x) for x in v), key=lambda x: json.dumps(x, sort_keys=True))
    return v
for q in ("drawn.qet", "741.qet", "fluid.qet", name):
    for tool, a in (("qet_project_info", dict(path=w(q))), ("qet_elements", dict(path=w(q))), ("qet_conductors", dict(path=w(q))), ("qet_items", dict(path=w(q))),
                    ("qet_check", dict(project=w(q))), ("qet_continuity", dict(project=w(q))), ("qet_layout_check", dict(project=w(q), verify_fixes=False, limit=100000))):
        one, t1 = c.call(tool, **a); two, t2 = py.call(tool, **a); x, y = even(one), even(two)
        say(x == y and "refused" not in one, "as in Python: " + tool + " " + ascii(q), ("%.1fs %.1fs" % (t1, t2),) + (() if x == y and "refused" not in one else ([(k, str(x.get(k))[:300], str(y.get(k))[:300]) for k in sorted(set(x) | set(y)) if x.get(k) != y.get(k)], one.get("refused"))))
for tool, a in (("qet_diff", dict(before=w("741.qet"), after=w("drawn.qet"))), ("qet_element_info", dict(path=os.path.join(lib, os.path.basename(coil)))), ("qet_element_search", dict(directory=lib, query="coil")), ("qet_script_api", {}), ("qet_recording_list", {})):
    one, t1 = c.call(tool, **a); two, t2 = py.call(tool, **a); x, y = even(one), even(two)
    say(x == y, "as in Python: " + tool, ("%.1fs %.1fs" % (t1, t2),) + (() if x == y else (str(one)[:600], str(two)[:600])))
# ---- small faults: both servers answer alike, and neither leads out
sep = "\\" if NT else "/"
up = sep.join([ws.replace("/", sep), "x", ".. ", ".. ", "ws-other", "secret.qet"]); os.makedirs(w("x"), exist_ok=True)
say(None, "the system takes '.. ' for a step up:", (os.path.exists(up), os.path.exists(sep.join([ws.replace("/", sep), "x", ".. ", "741.qet"]))))
for who, s in (("built-in", c), ("Python", py)):
    r, t = s.call("qet_project_info", path=up); say("folio_count" not in r, who + ": not read through '.. '", r)
    r, t = s.call("qet_project_new", output=sep.join([ws.replace("/", sep), "y", ".. ", ".. ", "ws-other", "made-%s.qet" % who]), title="t", folios=1)
    say(not [f for f in os.listdir(other) if f.startswith("made")], who + ": nor written", r)
    r, t = s.call("qet_edit", project=w("741.qet"), output=w("z.qet"), elements_dir=lib, operations=[{"op": "add_element", "folio": 0, "path": "common://a/.. /.. /x.elmt", "x": 0, "y": 0}])
    say("leads out" in str(r), who + ": no symbol through '.. '", r)
    r, t = s.call("qet_project_new", output=os.path.join(other, "way", "..", "..", "ws", "way.%s.qet" % who), title="t", folios=1)
    say(not os.path.exists(os.path.join(other, "way")), who + ": no folder made on the way", r.get("refused"))
    r, t = s.call("qet_element_info", path="common://" + os.path.basename(coil), elements_dir=lib); say("terminals" in r, who + ": a symbol by its collection name", r.get("refused"))
    r, t = s.call("qet_edit", project=w("741.qet"), output=w("new", who, "e.qet"), operations=[{"op": "add_folio"}]); say(r.get("ok") is True, who + ": edit into a new folder", r.get("hint") or r.get("refused"))
if NT:
    for who, s in (("built-in", c), ("Python", py)):
        r, t = s.call("qet_project_info", path="\\\\no-such-server-here\\share\\a.qet"); say("outside the workspace" in str(r) and t < 1, who + ": another computer is not asked", ("%.2fs" % t, r))
py.p.stdin.close(); py.p.wait(20)
endless = "WITH RECURSIVE n(i) AS (SELECT 1 UNION ALL SELECT i+1 FROM n) SELECT COUNT(*) AS n FROM n"
r, t = c.call("qet_query", project="741.qet", sql=endless, timeout=3); say(r.get("timed_out") is True and t < 15, "an endless query is stopped", ("%.1fs" % t, r))
r, t = c.call("qet_query", project="741.qet", sql=N); say(r.get("ok") is True, "works again after it", "%.2fs" % t)
t = time.time(); c.p.stdin.close(); say(c.p.wait(20) == 0, "stops when the client goes", "%.2fs" % (time.time() - t))
c = Client(ws); c.call("qet_query", project="741.qet", sql=N); before = len(programs()); c.p.kill(); c.p.wait(); time.sleep(4); after = programs()
say(before == 2 and not after, "nothing is left running when the client is killed", (before, after))
sys.exit(fail > 0)
