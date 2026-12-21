/*
 * Lightweight Bash-compatible subset shell for JB-OCC-WEB-003.
 *
 * NOTE: This is a documented subset (NOT full GNU Bash):
 *   Built-ins: ls, cat, echo, mkdir, rm, cp, mv, pwd, cd, jbocc, help, clear
 *   Operators: >, >> redirects, && and ; chaining, single/double quotes, $?
 */
(function (root, factory) {
  if (typeof module === "object" && module.exports) module.exports = factory();
  else root.JboShell = factory();
})(typeof globalThis !== "undefined" ? globalThis : this, function () {
  "use strict";

  const HELP_TEXT = [
    "jbocc Web Shell (lightweight Bash-compatible subset, NOT full GNU Bash)",
    "Built-ins: ls, cat, echo, mkdir, rm, cp, mv, pwd, cd, jbocc, help, clear",
    "Syntax:    cmd1 && cmd2 ; cmd3, echo \"hi\" > file, echo \"more\" >> file, $?",
  ].join("\n") + "\n";

  function splitChains(input) {
    const segs = [];
    let buf = "";
    let op = null;
    let quote = null;
    for (let i = 0; i < input.length; i++) {
      const ch = input[i];
      if (quote) {
        if (ch === quote) quote = null;
        buf += ch;
        continue;
      }
      if (ch === "'" || ch === '"') { quote = ch; buf += ch; continue; }
      if (ch === ";") {
        if (buf.trim()) segs.push({ cmd: buf.trim(), prevOp: op });
        buf = "";
        op = ";";
        continue;
      }
      if (ch === "&" && input[i + 1] === "&") {
        if (buf.trim()) segs.push({ cmd: buf.trim(), prevOp: op });
        buf = "";
        op = "&&";
        i++;
        continue;
      }
      buf += ch;
    }
    if (buf.trim()) segs.push({ cmd: buf.trim(), prevOp: op });
    return segs;
  }

  function tokenize(cmd) {
    const tokens = [];
    let cur = "";
    let quote = null;
    let hasTok = false;
    for (let i = 0; i < cmd.length; i++) {
      const ch = cmd[i];
      if (quote) {
        if (ch === quote) quote = null;
        else cur += ch;
        continue;
      }
      if (ch === "'" || ch === '"') { quote = ch; hasTok = true; continue; }
      if (/\s/.test(ch)) {
        if (hasTok) { tokens.push(cur); cur = ""; hasTok = false; }
        continue;
      }
      if (ch === ">") {
        if (hasTok) { tokens.push(cur); cur = ""; hasTok = false; }
        if (cmd[i + 1] === ">") { tokens.push(">>"); i++; }
        else tokens.push(">");
        continue;
      }
      cur += ch;
      hasTok = true;
    }
    if (hasTok) tokens.push(cur);
    return tokens;
  }

  async function execLine(vfs, input, opts) {
    const runJbocc = opts && typeof opts.runJbocc === "function" ? opts.runJbocc : null;
    const maxOutputBytes = (opts && opts.maxOutputBytes) || 64 * 1024;
    let stdout = "";
    let stderr = "";
    let exitCode = 0;

    function append(kind, text) {
      if (!text) return;
      if (kind === "out") stdout += text;
      else stderr += text;
      if (stdout.length + stderr.length > maxOutputBytes) {
        const allow = Math.max(0, maxOutputBytes - stdout.length);
        if (kind === "out") stdout = stdout.slice(0, maxOutputBytes);
        else stderr = stderr.slice(0, allow);
        throw Object.assign(new Error("Output limit exceeded"), { _truncated: true });
      }
    }

    try {
      for (const seg of splitChains(String(input || ""))) {
        if (seg.prevOp === "&&" && exitCode !== 0) continue;
        const rawTokens = tokenize(seg.cmd).map((t) =>
          t === "$?" ? String(vfs.lastExitCode) : t
        );
        if (!rawTokens.length) continue;

        let redirect = null;
        let redirPath = null;
        const args = [];
        for (let i = 0; i < rawTokens.length; i++) {
          if (rawTokens[i] === ">" || rawTokens[i] === ">>") {
            redirect = rawTokens[i];
            redirPath = rawTokens[++i];
          } else {
            args.push(rawTokens[i]);
          }
        }
        const cmd = args.shift();
        let cmdOut = "";
        let cmdErr = "";
        let code = 0;

        try {
          switch (cmd) {
            case "help":
              cmdOut = HELP_TEXT;
              break;
            case "pwd":
              cmdOut = vfs.cwd + "\n";
              break;
            case "cd": {
              const target = args[0] || "/";
              const next = vfs.listDir(target);
              void next;
              const p = target.startsWith("/") ? target : `${vfs.cwd}/${target}`;
              const parts = p.split("/").filter(Boolean);
              const stack = [];
              for (const part of parts) {
                if (part === "..") stack.pop();
                else if (part !== ".") stack.push(part);
              }
              vfs.cwd = "/" + stack.join("/");
              break;
            }
            case "ls":
              cmdOut = vfs.listDir(args[0]).join("\n") + (vfs.listDir(args[0]).length ? "\n" : "");
              break;
            case "echo":
              cmdOut = args.join(" ") + "\n";
              break;
            case "cat":
              if (!args.length) { cmdErr = "cat: missing file operand\n"; code = 1; break; }
              cmdOut = args.map((p) => vfs.readFile(p)).join("");
              break;
            case "mkdir":
              if (!args.length) { cmdErr = "mkdir: missing operand\n"; code = 1; break; }
              for (const d of args) vfs.mkdir(d);
              break;
            case "rm": {
              const targets = args.filter((a) => a !== "-r" && a !== "-f" && a !== "-rf");
              if (!targets.length) { cmdErr = "rm: missing operand\n"; code = 1; break; }
              for (const t of targets) {
                if (!vfs.deletePath(t) && !args.includes("-f") && !args.includes("-rf")) {
                  cmdErr += `rm: cannot remove '${t}': No such file or directory\n`;
                  code = 1;
                }
              }
              break;
            }
            case "cp":
              if (args.length < 2) { cmdErr = "cp: missing source/destination\n"; code = 1; break; }
              vfs.copy(args[0], args[1]);
              break;
            case "mv":
              if (args.length < 2) { cmdErr = "mv: missing source/destination\n"; code = 1; break; }
              vfs.move(args[0], args[1]);
              break;
            case "clear":
              cmdOut = "";
              break;
            case "jbocc":
              if (!runJbocc) {
                cmdErr = "jbocc: WASM compiler runtime is not loaded in this environment.\n";
                code = 127;
              } else {
                const res = await runJbocc(args, vfs);
                cmdOut = res.stdout || "";
                cmdErr = res.stderr || "";
                code = typeof res.exitCode === "number" ? res.exitCode : 0;
              }
              break;
            default:
              cmdErr = `${cmd}: command not found (see 'help' for supported Bash-subset built-ins)\n`;
              code = 127;
              break;
          }
        } catch (err) {
          cmdErr += `${cmd}: ${err && err.message ? err.message : String(err)}\n`;
          code = 1;
        }

        if (redirect && redirPath) {
          try {
            const existing = redirect === ">>" && vfs.exists(redirPath) ? vfs.readFile(redirPath) : "";
            vfs.writeFile(redirPath, existing + cmdOut);
            cmdOut = "";
          } catch (err) {
            cmdErr += `redirect: ${err && err.message ? err.message : String(err)}\n`;
            code = 1;
          }
        }

        append("out", cmdOut);
        append("err", cmdErr);
        exitCode = code;
        vfs.lastExitCode = exitCode;
      }
    } catch (err) {
      if (err && err._truncated) {
        return { stdout, stderr: stderr + "\n[output truncated at limit]\n", exitCode: 1, truncated: true };
      }
      throw err;
    }

    return { stdout, stderr, exitCode, truncated: false };
  }

  return { execLine, splitChains, tokenize, HELP_TEXT };
});
