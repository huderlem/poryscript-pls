#!/usr/bin/env python3
# Usage: python3 fakeclient.py --check SERVER   (see --help for the rest)
"""A scripted language client that stands in for VS Code and the poryscript extension.

  fakeclient.py [options] SERVER PROJECT SCRIPT.json      run one server, print the transcript
  fakeclient.py --diff OTHER [options] SERVER PROJECT S   run both servers, diff the transcripts
  fakeclient.py --check [options] SERVER                  run every script in scripts/ on a copy of
                                                          project/, and diff with transcripts/ (from the Go server)

PROJECT is a directory laid out like a decomp project. The server's own requests are
answered from it as client/src/extension.ts answers them. SCRIPT is a list of steps:

  {"request": METHOD, "params": ...}  send, and wait for the reply (not if "wait": false)
  {"notify": METHOD, "params": ...}   send, and wait until the server is quiet
  {"open": FILE}                      textDocument/didOpen with the file's text
  {"change": FILE, "text": ...}       didChange; the server's reads then get the new text
  {"settings": {...}}                 change settings, and send didChangeConfiguration
  {"fail": METHOD, "error": ...}      answer METHOD with an error from now on (null: normally)
  {"silent": METHOD}                  never answer METHOD from now on
  {"openOnRead": true}                from now on, do as VS Code does: the first poryscript/readfs of
                                      a file opens it, so a didOpen is sent before the answer
  {"resolve": N}                      codeAction/resolve for item N of the last reply with a list
  {"raw": TEXT}                       write bytes as they are
  {"eof": true}                       close stdin (also done after the last step)

${ROOT} in a string is the URI path of the project, and is written back into the transcript.
A client without configuration or workspaceFolders support is just a matter of the
capabilities in the script's initialize request.

Transcript: '--> ' from the client, with long strings shortened, and '<-- ' from the server, both with sorted keys, then
stderr without timestamps, and the exit status. Completion items are sorted, as Go's order is
random; --exact turns that off. After "openOnRead" the Go server handles several messages at
once, in a random order, so each step's messages are sorted and the ids of the server's requests
are written as "*". After "silent" stderr is left out, because in Go it is a race with the exit.

A step without a reply to wait for ends when the server has sent nothing for --quiet
milliseconds. On a slow machine, a longer pause splits a step: raise it if transcripts vary.
"""
import argparse, copy, difflib, json, os, pathlib, queue, re, shutil, subprocess, sys, tempfile, threading, time, urllib.parse

DEFAULT_SETTINGS = {
    "commandIncludes": ["asm/macros/event.inc", "asm/macros/movement.inc"],
    "symbolIncludes": [
        {"expression": r"^\s*def_special\s+(\w+)", "type": "special", "file": "data/specials.inc"},
        {"expression": r"^\s*#define\s+(FLAG_\w+)\s+(.+)", "type": "define", "file": "include/constants/flags.h"},
        {"expression": r"^\s*#define\s+(VAR_\w+)\s+(.+)", "type": "define", "file": "include/constants/vars.h"},
        {"expression": r"^\s*#define\s+(ITEM_\w+)\s+(.+)", "type": "define", "file": "include/constants/items.h"},
        {"expression": r"^\s*#define\s+(SE_\w+)\s+(.+)", "type": "define", "file": "include/constants/songs.h"},
        {"expression": r"^\s*#define\s+(MUS_\w+)\s+(.+)", "type": "define", "file": "include/constants/songs.h"},
        {"expression": r"^\s*#define\s+(MAP_SCRIPT_\w+)\s+(.+)", "type": "define", "file": "include/constants/map_scripts.h"}],
    "fontConfigFilepath": "tools/poryscript/font_config.json",
    "commandConfigFilepath": "tools/poryscript/command_config.json",
    "trace": {"server": "off"},
    "poryscript-pls": {"path": None},
}


class Client:
    def __init__(self, args, server):
        self.args, self.root = args, os.path.abspath(args.project)
        self.lines, self.inbox = [], queue.Queue()
        self.settings = copy.deepcopy(DEFAULT_SETTINGS)
        self.fail, self.silent, self.overlay, self.opened, self.open_on_read = {}, set(), {}, set(), False
        self.next_id, self.version, self.pending, self.last = 0, 1, {}, None
        self.proc = subprocess.Popen([server], cwd=self.root, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.err = b""
        self.threads = [threading.Thread(target=t, daemon=True) for t in (self.read_stdout, self.read_stderr)]
        for t in self.threads:
            t.start()

    def read_stdout(self):
        f = self.proc.stdout
        while True:
            length = None
            while True:
                line = f.readline()
                if not line:
                    self.inbox.put(None)
                    return
                if line == b"\r\n":
                    break
                m = re.fullmatch(rb"Content-Length: (\d+)\r\n", line)
                if not m:
                    self.inbox.put({"BAD HEADER": repr(line)})
                    return
                length = int(m.group(1))
            self.inbox.put(json.loads(f.read(length)))

    def read_stderr(self):
        self.err = self.proc.stderr.read()

    # What the client sends comes from the project and the script, so its start is enough.
    def shorten(self, x):
        if isinstance(x, str) and len(x) > 200:
            return x[:40] + "... (%d characters)" % len(x)
        if isinstance(x, list):
            return [self.shorten(i) for i in x]
        if isinstance(x, dict):
            return {k: self.shorten(v) for k, v in x.items()}
        return x

    def log(self, arrow, message):
        if arrow == "--> ":
            message = self.shorten(message)
        if self.open_on_read and "id" in message and ("method" in message) == (arrow == "<-- "):
            message = dict(message, id="*")
        self.lines.append(arrow + json.dumps(message, sort_keys=True, ensure_ascii=False).replace(self.root, "${ROOT}"))

    def write(self, message):
        self.log("--> ", message)
        body = json.dumps(message, ensure_ascii=False, separators=(",", ":")).encode()
        self.write_raw(b"Content-Length: %d\r\n\r\n" % len(body) + body)

    def write_raw(self, data):
        try:
            self.proc.stdin.write(data)
            self.proc.stdin.flush()
        except (BrokenPipeError, ValueError):
            self.lines.append("(the server no longer reads)")

    # The files are read as by VS Code: without a byte order mark.
    def text(self, path):
        path = os.path.normpath(path)
        if path in self.overlay:
            return self.overlay[path]
        if not os.path.exists(path):
            return None
        return pathlib.Path(path).read_bytes().decode("utf-8-sig", "replace")

    def result(self, method, params):
        if method == "poryscript/readfile":
            return self.text(os.path.join(self.root, params)) or ""
        if method == "poryscript/readfs":
            return self.text(urllib.parse.unquote(urllib.parse.urlparse(params).path))
        if method == "poryscript/getPoryscriptFiles":
            return [str(p) for p in sorted(pathlib.Path(self.root).rglob("*.pory"))][:1024]
        if method == "poryscript/getfileuri":
            return pathlib.Path(os.path.join(self.root, params)).as_uri()
        if method == "workspace/configuration":
            return [self.settings if i.get("section") == "languageServerPoryscript" else None for i in params["items"]]
        if method == "client/registerCapability":
            return None
        raise KeyError

    def receive(self, message):
        if message.get("id") in self.pending and self.pending[message.get("id")] == "textDocument/completion" and "method" not in message:
            if not self.args.exact and isinstance(message.get("result"), list):
                message["result"].sort(key=lambda i: json.dumps(i, sort_keys=True))
        self.log("<-- ", message)
        if "method" not in message:
            self.pending.pop(message["id"], None)
            if isinstance(message.get("result"), list):
                self.last = message["result"]
            return
        method = message["method"]
        if "id" not in message or method in self.silent:
            return
        time.sleep(self.args.latency / 1000)
        if self.open_on_read and method == "poryscript/readfs" and method not in self.fail:
            self.did_open(urllib.parse.unquote(urllib.parse.urlparse(message["params"]).path))
        reply = {"jsonrpc": "2.0", "id": message["id"]}
        if self.fail.get(method):
            reply["error"] = self.fail[method]
        else:
            try:
                reply["result"] = self.result(method, message.get("params"))
            except KeyError:
                reply["error"] = {"code": -32601, "message": "Unhandled method " + method}
        self.write(reply)

    # The extension's documentSelector: .pory files, scripts.inc and text.inc.
    def did_open(self, path):
        path = os.path.normpath(path)
        text = self.text(path)
        if path in self.opened or text is None or not re.search(r"(\.pory|/scripts\.inc|/text\.inc)$", path):
            return
        self.opened.add(path)
        self.notify("textDocument/didOpen", {"textDocument": {"uri": pathlib.Path(path).as_uri(), "languageId": "poryscript" if path.endswith(".pory") else "poryscript-asm", "version": 1, "text": text}}, False)

    # Returns False once the server has closed its output.
    def pump(self, done, timeout):
        while not done():
            try:
                message = self.inbox.get(timeout=timeout)
            except queue.Empty:
                return True
            if message is None:
                self.inbox.put(None)
                return False
            self.receive(message)
        return True

    def subst(self, x):
        if isinstance(x, str):
            return x.replace("${ROOT}", self.root)
        if isinstance(x, list):
            return [self.subst(i) for i in x]
        if isinstance(x, dict):
            return {k: self.subst(v) for k, v in x.items()}
        return x

    def request(self, method, params, wait=True):
        id, self.next_id = self.next_id, self.next_id + 1
        self.pending[id] = method
        message = {"jsonrpc": "2.0", "id": id, "method": method}
        if params is not None:
            message["params"] = params
        self.write(message)
        if wait:
            self.pump(lambda: id not in self.pending, self.args.timeout)
            if id in self.pending:
                self.lines.append("(no reply to request %d)" % id)

    def notify(self, method, params, wait=True):
        message = {"jsonrpc": "2.0", "method": method}
        if params is not None:
            message["params"] = params
        self.write(message)
        if wait:
            self.pump(lambda: False, self.args.quiet / 1000)

    def step(self, s):
        s = self.subst(s)
        wait = s.get("wait", True)
        if "request" in s:
            self.request(s["request"], s.get("params"), wait)
        elif "notify" in s:
            self.notify(s["notify"], s.get("params"), wait)
        elif "open" in s:
            path = os.path.join(self.root, s["open"])
            self.opened.add(os.path.normpath(path))
            self.notify("textDocument/didOpen", {"textDocument": {"uri": pathlib.Path(path).as_uri(), "languageId": "poryscript", "version": 1, "text": self.text(path) or ""}}, wait)
        elif "change" in s:
            path = os.path.normpath(os.path.join(self.root, s["change"]))
            self.overlay[path] = s["text"]
            self.version += 1
            self.notify("textDocument/didChange", {"textDocument": {"uri": pathlib.Path(path).as_uri(), "version": self.version}, "contentChanges": [{"text": s["text"]}]}, wait)
        elif "settings" in s:
            self.settings.update(s["settings"])
            self.notify("workspace/didChangeConfiguration", {"settings": None}, wait)
        elif "fail" in s:
            self.fail[s["fail"]] = s["error"]
        elif "silent" in s:
            self.silent.add(s["silent"])
        elif "openOnRead" in s:
            self.open_on_read = s["openOnRead"]
        elif "resolve" in s:
            self.request("codeAction/resolve", self.last[s["resolve"]] if self.last else None, wait)
        elif "raw" in s:
            self.lines.append("--> raw " + json.dumps(s["raw"]))
            self.write_raw(s["raw"].encode())
            if wait:
                self.pump(lambda: False, self.args.quiet / 1000)
        elif "eof" in s:
            self.close()
        else:
            sys.exit("unknown step: %r" % s)

    def close(self):
        if not self.proc.stdin.closed:
            self.lines.append("--> EOF")
            try:
                self.proc.stdin.close()
            except BrokenPipeError:
                pass

    def run(self, script):
        try:
            for s in script:
                start = len(self.lines)
                self.step(s)
                if self.open_on_read:
                    self.lines[start:] = sorted(self.lines[start:])
            self.close()
            self.pump(lambda: False, self.args.timeout)
            try:
                status = self.proc.wait(self.args.timeout)
            except subprocess.TimeoutExpired:
                status = "still running"
        finally:
            self.proc.kill()
            self.proc.wait()
        for t in self.threads:
            t.join()
        if self.silent:
            self.err = b""
        err = re.sub(r"\d{4}/\d\d/\d\d \d\d:\d\d:\d\d ", "", self.err.decode("utf-8", "replace")).replace(self.root, "${ROOT}")
        return self.lines + ["stderr: " + l for l in err.splitlines()] + ["exit: %s" % status]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("server")
    p.add_argument("project", nargs="?")
    p.add_argument("script", nargs="?")
    p.add_argument("--diff", metavar="OTHER", help="also run OTHER, and compare")
    p.add_argument("--check", action="store_true", help="compare with transcripts/")
    p.add_argument("--latency", type=float, default=0, help="milliseconds before each answer to the server")
    p.add_argument("--quiet", type=float, default=400, help="milliseconds without a message that end a notification's step")
    p.add_argument("--timeout", type=float, default=10, help="seconds to wait for a reply, and for the exit")
    p.add_argument("--exact", action="store_true", help="keep the order of completion items")
    args = p.parse_args()
    here = pathlib.Path(__file__).resolve().parent
    if args.check:
        # A copy, because the path of the checkout can contain characters that a URI escapes.
        temp = tempfile.TemporaryDirectory()
        args.project = os.path.join(temp.name, "project")
        shutil.copytree(here / "project", args.project)
    elif not args.script:
        p.error("PROJECT and SCRIPT are needed")
    if pathlib.Path(os.path.abspath(args.project)).as_uri() != "file://" + os.path.abspath(args.project):
        sys.exit("the project's path can't contain spaces or other characters that a URI escapes")

    def run(server, script):
        return Client(args, os.path.abspath(server)).run(json.loads(pathlib.Path(script).read_text()))

    def compare(lines, other, name, other_name):
        diff = list(difflib.unified_diff(lines, other, name, other_name, lineterm="", n=2))
        print("\n".join(diff) if diff else "%s: identical, %d lines" % (other_name, len(lines)))
        return bool(diff)

    if args.check:
        failed = 0
        for script in sorted((here / "scripts").glob("*.json")):
            transcript = here / "transcripts" / (script.stem + ".txt")
            failed += compare(transcript.read_text().splitlines(), run(args.server, script), transcript.name, script.name)
        sys.exit(failed > 0)
    lines = run(args.server, args.script)
    if args.diff:
        sys.exit(compare(lines, run(args.diff, args.script), args.server, args.diff))
    print("\n".join(lines))


if __name__ == "__main__":
    main()
