# `jbocc` — Browser Runtime Integration (RFC-009)

Embed `jbocc` in browser and Node.js applications with isolated VM instances, native JavaScript function registration, live foreign object references, and cooperative execution lifecycles.

## Quick Start

```javascript
import { VM } from "jbocc";

const vm = new VM({ language: "jbo", execution: "manual" });

// Register a native JS function (with optional explicit type metadata)
vm.register({
  name: "notify",
  parameters: [{ name: "message", type: "string" }],
  returns: "void",
  handler: (msg) => console.log(msg),
});

// Register a live foreign object (zero-copy handle, preserves `this`)
class Motor {
  speed = 0;
  enabled = false;
  setSpeed(speed) { this.speed = speed; }
  stop() { this.speed = 0; this.enabled = false; }
}
const motor = new Motor();
vm.register("motor", motor);

vm.writeField("motor", "speed", 80); // motor.speed === 80 immediately
vm.callMethod("motor", "stop");       // motor.speed === 0, motor.enabled === false

await vm.load('pa sumji re. cusku "hello from jbocc".');
const res = await vm.run();
console.log(res.stdout);

vm.dispose();
```

## Security & Ownership

- **Translate interfaces, not state:** Registered objects remain owned by JavaScript; guest handles never deep-copy objects.
- **Default capability boundaries:** Prototype-escape members (`constructor`, `__proto__`, `prototype`, etc.) are denied by default. Use `{ allow, deny, readOnly, fieldTypes }` policies to restrict exposure further.
- **Disposal:** `vm.dispose()` releases VM handles and removes owned event listeners without destroying independently owned host objects shared with other VMs.

## Tests

```bash
npm test
```
