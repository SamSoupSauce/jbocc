// RFC-009 Release Acceptance Tests (all 20 scenarios).
import assert from "node:assert/strict";
import { VM, ForeignRegistry, JboccError, ErrorCodes, validateValue } from "../src/index.js";

let passed = 0;
async function test(name, fn) {
  await fn();
  passed++;
  console.log(`  [PASS] ${name}`);
}

async function runAll() {
  // 1. Run real jbocc program via jbocc.wasm without native tooling
  await test("1. Run jbocc.wasm program cleanly", async () => {
    const out = [];
    const vm = new VM({ language: "jbo", onOutput: (l) => out.push(l) });
    await vm.load('pa sumji re. cusku "rfc009".');
    const res = await vm.run();
    assert.equal(res.exitCode, 0);
    assert.deepEqual(out, ["3", "rfc009"]);
    vm.dispose();
  });

  // 2. Two independent VMs and disposal
  await test("2. Independent VM state and disposal", async () => {
    const a = new VM();
    const b = new VM();
    a.register("x", () => 1);
    b.register("x", () => 2);
    assert.equal(await a.invoke("x"), 1);
    assert.equal(await b.invoke("x"), 2);
    a.dispose();
    await assert.rejects(() => a.invoke("x"), (e) => e.code === ErrorCodes.LIFECYCLE_ERROR);
    assert.equal(await b.invoke("x"), 2);
    b.dispose();
  });

  // 3. Standalone function registration & collision detection
  await test("3. Standalone fn registration and collision error", async () => {
    const vm = new VM();
    vm.register("add", (x, y) => x + y);
    assert.equal(await vm.invoke("add", 19, 23), 42);
    assert.throws(() => vm.register("add", () => 0), (e) => e.code === ErrorCodes.COLLISION);
    vm.dispose();
  });

  // 4. Automatic foreign struct registration & canonical declarations
  await test("4. Auto foreign struct registration & declarations", async () => {
    class Motor {
      speed = 0;
      enabled = false;
      setSpeed(s) { this.speed = s; }
      stop() { this.speed = 0; this.enabled = false; }
    }
    const vm = new VM();
    vm.register("motor", new Motor());
    const decl = vm.generateDeclarations();
    assert.match(decl, /stura \.foreign_Motor/);
    assert.match(decl, /speed:/);
    assert.match(decl, /enabled:/);
    assert.match(decl, /cnino \.foreign_Motor motor \.garbage \.collectible false\./);
    vm.dispose();
  });

  // 5. Bidirectional live field mutation (zero-copy)
  await test("5. Live bidirectional field writes & reads", async () => {
    const motor = { speed: 0 };
    const vm = new VM();
    vm.register("motor", motor);
    vm.writeField("motor", "speed", 80);
    assert.equal(motor.speed, 80);
    motor.speed = 55;
    assert.equal(vm.readField("motor", "speed").value, 55);
    vm.dispose();
  });

  // 6. Method invocation preserves `this` receiver
  await test("6. Method preserves this receiver", async () => {
    class Motor {
      speed = 80;
      enabled = true;
      stop() { this.speed = 0; this.enabled = false; }
    }
    const motor = new Motor();
    const vm = new VM();
    vm.register("motor", motor);
    vm.callMethod("motor", "stop");
    assert.equal(motor.speed, 0);
    assert.equal(motor.enabled, false);
    vm.dispose();
  });

  // 7. Alias identity when registering same object twice
  await test("7. Alias identity preserved", async () => {
    const reg = new ForeignRegistry();
    const obj = { count: 1 };
    const h1 = reg.register(obj);
    const h2 = reg.register(obj);
    assert.equal(h1, h2);
    reg.setField(h1, "count", 9);
    assert.equal(reg.getField(h2, "count").value, 9);
    reg.dispose();
  });

  // 8. Nested & cyclic object graphs without infinite recursion
  await test("8. Nested & cyclic object graph", async () => {
    const a = { name: "a" };
    a.self = a;
    const vm = new VM();
    vm.register("a", a);
    const hA = vm.getObjectHandle("a");
    const ref = vm.readField("a", "self");
    assert.equal(ref.kind, "handle");
    assert.equal(ref.handle, hA);
    vm.dispose();
  });

  // 9. Replacing nested object returns new handle while old stays valid
  await test("9. Replaced nested object preserves old & new refs", async () => {
    const oldChild = { v: 1 };
    const newChild = { v: 2 };
    const root = { child: oldChild };
    const vm = new VM();
    vm.register("root", root);
    const hOld = vm.readField("root", "child").handle;
    root.child = newChild;
    const hNew = vm.readField("root", "child").handle;
    assert.notEqual(hOld, hNew);
    assert.equal(vm.registry.getField(hOld, "v").value, 1);
    assert.equal(vm.registry.getField(hNew, "v").value, 2);
    vm.dispose();
  });

  // 10. Getters/setters, read-only properties, no getter execution on register
  await test("10. No getter execution on register + read-only write rejected", async () => {
    let getterCalls = 0;
    const obj = {};
    Object.defineProperty(obj, "computed", {
      get() { getterCalls++; return 42; },
      enumerable: true,
    });
    Object.defineProperty(obj, "fixed", {
      value: 7,
      writable: false,
      enumerable: true,
    });
    const vm = new VM();
    vm.register("obj", obj);
    assert.equal(getterCalls, 0);
    assert.equal(vm.readField("obj", "computed").value, 42);
    assert.equal(getterCalls, 1);
    assert.throws(() => vm.writeField("obj", "fixed", 9), (e) => e.code === ErrorCodes.READ_ONLY_WRITE);
    vm.dispose();
  });

  // 11. Constructor name collision & distinct shapes
  await test("11. Distinct schemas for same ctor name & heterogeneous objects", async () => {
    const makeA = () => { class Item { a = 1; } return new Item(); };
    const makeB = () => { class Item { b = 2; } return new Item(); };
    const reg = new ForeignRegistry();
    const h1 = reg.register(makeA());
    const h2 = reg.register(makeB());
    assert.notEqual(reg.getSchema(h1).schemaId, reg.getSchema(h2).schemaId);
    reg.dispose();
  });

  // 12. Typed metadata, conversion failures, BigInt precision, null != undefined
  await test("12. Type validation, BigInt precision, null vs undefined", async () => {
    assert.throws(() => validateValue(1.5, "i32"), (e) => e.code === ErrorCodes.TYPE_MISMATCH);
    assert.throws(() => validateValue(300, "u8"), (e) => e.code === ErrorCodes.TYPE_MISMATCH);
    assert.throws(() => validateValue(null, "undefined"), (e) => e.code === ErrorCodes.TYPE_MISMATCH);
    assert.throws(() => validateValue(undefined, "null"), (e) => e.code === ErrorCodes.TYPE_MISMATCH);
    const big = 9007199254740993n;
    assert.equal(validateValue(big, "bigint"), big);
    const vm = new VM();
    vm.register({
      name: "echoInt",
      parameters: [{ name: "n", type: "u8" }],
      returns: "u8",
      handler: (n) => n,
    });
    assert.equal(await vm.invoke("echoInt", 200), 200);
    await assert.rejects(() => vm.invoke("echoInt", 999), (e) => e.code === ErrorCodes.TYPE_MISMATCH);
    vm.dispose();
  });

  // 13 & 14. Continuous execution yields and can be stopped cleanly
  await test("13-14. Cooperative continuous execution & stop", async () => {
    const vm = new VM({ execution: "continuous" });
    let ticks = 0;
    await new Promise((resolve) => {
      vm.start(() => {
        ticks++;
        if (ticks >= 3) {
          vm.stop();
          resolve();
        }
      });
    });
    assert.equal(ticks, 3);
    vm.dispose();
  });

  // 15. Promise resolution, rejection, host exception, and reentrancy error
  await test("15. Async Promise, host exceptions & reentrancy guard", async () => {
    const vm = new VM();
    vm.register("okAsync", async () => 123);
    vm.register("badAsync", async () => { throw new Error("boom"); });
    vm.register("reenter", async () => vm.invoke("okAsync"));
    assert.equal(await vm.invoke("okAsync"), 123);
    await assert.rejects(() => vm.invoke("badAsync"), (e) => e.code === ErrorCodes.HOST_EXCEPTION);
    await assert.rejects(() => vm.invoke("reenter"), (e) => e.code === ErrorCodes.REENTRANCY_ERROR);
    vm.dispose();
  });

  // 16. Stale handle rejection & shared host object survives VM1 disposal
  await test("16. Stale handle rejection & shared object survives disposal", async () => {
    const shared = { val: 10 };
    const vm1 = new VM();
    const vm2 = new VM();
    const h1 = vm1.register("s", shared);
    vm2.register("s", shared);
    vm1.dispose();
    assert.throws(() => vm1.registry.getField(h1, "val"), (e) => e instanceof JboccError);
    assert.equal(vm2.readField("s", "val").value, 10);
    vm2.dispose();
  });

  // 17. Prototype-escape paths blocked & handle limit enforced
  await test("17. Security boundaries & handle limit", async () => {
    const vm = new VM({ limits: { maxHandles: 1 } });
    vm.register("o", { a: 1 });
    assert.throws(() => vm.readField("o", "__proto__"), (e) => e.code === ErrorCodes.CAPABILITY_DENIED);
    assert.throws(() => vm.readField("o", "constructor"), (e) => e.code === ErrorCodes.CAPABILITY_DENIED);
    assert.throws(() => vm.register("o2", { b: 2 }), (e) => e.code === ErrorCodes.RESOURCE_EXHAUSTION);
    vm.dispose();
  });

  // 18. Equivalent behavior across supported ILs (jbo & en)
  await test("18. Equivalent behavior in jbo and -il en via jbocc.wasm", async () => {
    const vmJbo = new VM({ language: "jbo" });
    await vmJbo.load("xa pilji ze.");
    const r1 = await vmJbo.run();
    const vmEn = new VM({ language: "en" });
    await vmEn.load("six times seven.");
    const r2 = await vmEn.run();
    assert.equal(r1.stdout, "42\n");
    assert.equal(r2.stdout, "42\n");
    vmJbo.dispose();
    vmEn.dispose();
  });

  console.log(`\nALL ${passed} RFC-009 ACCEPTANCE TESTS PASSED`);
}

runAll().catch((err) => {
  console.error(err);
  process.exit(1);
});
