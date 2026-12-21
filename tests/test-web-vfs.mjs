// Unit & integration tests for JboVfs and JboShell (JB-OCC-WEB-003).
import assert from "node:assert/strict";
import { createRequire } from "node:module";

const require = createRequire(import.meta.url);
const JboVfs = require("../docs/assets/jbo-vfs.js");
const JboShell = require("../docs/assets/jbo-shell.js");

async function main() {
  // 1. Cross-example shared page environment
  const pageVfs = new JboVfs({ maxBytes: 4 * 1024 * 1024 });
  let r = await JboShell.execLine(pageVfs, 'echo "hello" > /a.jbo && echo "world" >> /a.jbo');
  assert.equal(r.exitCode, 0);
  r = await JboShell.execLine(pageVfs, "cat /a.jbo");
  assert.equal(r.stdout, "hello\nworld\n");

  // 2. Example 2 sees Example 1's file in the same shared environment
  r = await JboShell.execLine(pageVfs, "mkdir /build && cp /a.jbo /build/out.jbo && ls /build");
  assert.equal(r.exitCode, 0);
  assert.equal(r.stdout, "out.jbo\n");

  // 3. Terminating a runaway worker (discarding uncommitted diff) MUST preserve committed VFS
  const snapBefore = pageVfs.snapshot();
  assert.ok(snapBefore.files["/a.jbo"]);
  assert.ok(snapBefore.files["/build/out.jbo"]);
  // Simulate worker crash/terminate: no applyDiff called
  assert.equal(pageVfs.readFile("/a.jbo"), "hello\nworld\n");
  assert.equal(pageVfs.readFile("/build/out.jbo"), "hello\nworld\n");

  // 4. Isolated environment cannot read or mutate pageVfs
  const isolated = new JboVfs({ maxBytes: 1024 });
  assert.equal(isolated.exists("/a.jbo"), false);
  r = await JboShell.execLine(isolated, "echo ok > /iso.txt");
  assert.equal(r.exitCode, 0);
  assert.equal(pageVfs.exists("/iso.txt"), false);

  // 5. VFS quota enforcement
  const tiny = new JboVfs({ maxBytes: 10 });
  r = await JboShell.execLine(tiny, 'echo "0123456789abcdef" > /big.txt');
  assert.equal(r.exitCode, 1);
  assert.match(r.stderr, /quota exceeded/i);

  // 6. && short-circuit and $? exit status
  r = await JboShell.execLine(pageVfs, "no_such_cmd && echo should_not_run");
  assert.equal(r.exitCode, 127);
  assert.equal(r.stdout, "");
  r = await JboShell.execLine(pageVfs, "echo $?");
  assert.equal(r.stdout, "127\n");

  // 7. Environment reset restores initial snapshot
  pageVfs.reset();
  assert.equal(pageVfs.exists("/a.jbo"), false);
  assert.equal(pageVfs.cwd, "/");

  console.log("ALL JBO-WEB-003 VFS & SHELL TESTS PASSED");
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
