import re, sys, os, collections
root = sys.argv[1]
inc_dirs = [f"{root}/src", f"{root}/src/include", f"{root}/libaegisub/include", f"{root}/src/libresrc"]
pat = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.M)
cache = {}
def resolve(name, cur):
    for d in [os.path.dirname(cur)] + inc_dirs:
        p = os.path.normpath(os.path.join(d, name))
        if os.path.isfile(p): return p
    return None
def deps(f):
    if f not in cache:
        try: txt = open(f, errors="ignore").read()
        except OSError: txt = ""
        cache[f] = pat.findall(txt)
    return cache[f]
def closure(entry):
    seen, ext, parent = {entry}, set(), {}
    q = collections.deque([entry])
    while q:
        f = q.popleft()
        for _, n in deps(f):
            p = resolve(n, f)
            if p is None: ext.add(n); continue
            if p not in seen: seen.add(p); parent[p] = f; q.append(p)
    return seen, ext, parent
def chain(p, parent):
    out = [p]
    while out[-1] in parent: out.append(parent[out[-1]])
    return [os.path.relpath(x, root) for x in reversed(out)]
GUI = re.compile(r'(video_display|video_controller|audio_|base_grid|dialog_|frame_main|visual_tool|subs_edit|subs_grid|selection_controller|text_selection|command/|context\.h|project\.h|subs_controller|async_video)')
targets = sys.argv[2:]
for t in targets:
    e = os.path.join(root, t)
    seen, ext, parent = closure(e)
    rel = sorted(os.path.relpath(x, root) for x in seen)
    wx = sorted(n for n in ext if n.startswith("wx/"))
    gui = [r for r in rel if GUI.search(r)]
    print(f"\n### {t}\n  files in include closure: {len(rel)}   wx headers reached: {len(wx)}   GUI/audio/video-ish headers: {len(gui)}")
    for key in ("include/aegisub/context.h", "project.h", "video_controller.h", "audio_controller.h"):
        p = os.path.join(root, "src", key)
        if p in seen: print(f"  reaches {key}: " + " -> ".join(chain(p, parent)))
