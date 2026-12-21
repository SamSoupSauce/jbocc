import { JboccError, ErrorCodes } from "./errors.js";
import { ForeignRegistry } from "./foreign.js";
import { validateValue, isHostObject, escapeIdentifier } from "./convert.js";

let nextVmId = 1;

export class VM {
  constructor(options = {}) {
    this.id = options.id || `vm-${nextVmId++}`;
    this.language = options.language || "jbo";
    this.execution = options.execution || "manual"; // "manual" | "continuous" | "hook"
    this.limits = {
      maxMemoryBytes: options.limits?.maxMemoryBytes ?? 16 * 1024 * 1024,
      maxHandles: options.limits?.maxHandles ?? 4096,
      maxQueue: options.limits?.maxQueue ?? 64,
      maxInstructionsPerSlice: options.limits?.maxInstructionsPerSlice ?? 1000,
    };
    this.onOutput = options.onOutput || (() => {});
    this.onDiagnostic = options.onDiagnostic || (() => {});
    this.wasmLoader = options.wasmLoader || null;

    this.registry = options.hostRegistry || new ForeignRegistry({
      vmId: this.id,
      maxHandles: this.limits.maxHandles,
    });
    this._ownsRegistry = !options.hostRegistry;

    this._functions = new Map(); // name -> { name, parameters, returns, handler }
    this._objects = new Map();   // name -> { name, handleId }
    this._guestState = new Map();
    this._source = null;
    this._loaded = false;
    this._running = false;
    this._inEntry = false;
    this._disposed = false;
    this._sliceTimer = null;
    this._queue = Promise.resolve();
    this._queuedCount = 0;
    this._ownedListeners = [];
    this._wasmFactory = null;
  }

  _assertAlive(operation) {
    if (this._disposed) {
      throw new JboccError(ErrorCodes.LIFECYCLE_ERROR, `VM '${this.id}' has been disposed`, {
        vmId: this.id,
        operation,
      });
    }
  }

  /**
   * Register a native JS function OR a live foreign object instance.
   * Accepts:
   *   vm.register("log", fn)
   *   vm.register({ name, parameters, returns, handler })
   *   vm.register("motor", motorInstance, policy)
   */
  register(nameOrSpec, target, policy = {}) {
    this._assertAlive("register");
    if (typeof nameOrSpec === "object" && nameOrSpec !== null) {
      const { name, parameters = [], returns = "dynamic", handler } = nameOrSpec;
      if (!name || typeof handler !== "function") {
        throw new JboccError(ErrorCodes.TYPE_MISMATCH, "Invalid function registration spec", {
          vmId: this.id,
          operation: "register",
          member: name,
        });
      }
      if (this._functions.has(name) || this._objects.has(name)) {
        throw new JboccError(ErrorCodes.COLLISION, `Registration collision for '${name}'`, {
          vmId: this.id,
          operation: "register",
          member: name,
        });
      }
      this._functions.set(name, { name, parameters, returns, handler });
      return name;
    }

    const name = nameOrSpec;
    if (typeof target === "function") {
      if (this._functions.has(name) || this._objects.has(name)) {
        throw new JboccError(ErrorCodes.COLLISION, `Registration collision for '${name}'`, {
          vmId: this.id,
          operation: "register",
          member: name,
        });
      }
      this._functions.set(name, { name, parameters: [], returns: "dynamic", handler: target });
      return name;
    }

    if (isHostObject(target)) {
      if (this._objects.has(name) || this._functions.has(name)) {
        throw new JboccError(ErrorCodes.COLLISION, `Registration collision for '${name}'`, {
          vmId: this.id,
          operation: "register",
          member: name,
        });
      }
      const handleId = this.registry.register(target, policy);
      this._objects.set(name, { name, handleId });
      return handleId;
    }

    throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Cannot register '${name}' of type ${typeof target}`, {
      vmId: this.id,
      operation: "register",
      member: name,
    });
  }

  getObjectHandle(name) {
    this._assertAlive("getObjectHandle");
    const rec = this._objects.get(name);
    if (!rec) {
      throw new JboccError(ErrorCodes.MISSING_MEMBER, `No registered object '${name}'`, {
        vmId: this.id,
        operation: "getObjectHandle",
        member: name,
      });
    }
    return rec.handleId;
  }

  readField(objectName, field) {
    this._assertAlive("readField");
    return this.registry.getField(this.getObjectHandle(objectName), field);
  }

  writeField(objectName, field, value) {
    this._assertAlive("writeField");
    return this.registry.setField(this.getObjectHandle(objectName), field, value);
  }

  callMethod(objectName, method, ...args) {
    this._assertAlive("callMethod");
    return this.registry.invokeMethod(this.getObjectHandle(objectName), method, args);
  }

  /** Generate canonical guest binding declarations for registered fns & foreign structs. */
  generateDeclarations() {
    this._assertAlive("generateDeclarations");
    const lines = [];
    const seenSchemas = new Set();
    for (const { name, handleId } of this._objects.values()) {
      const schema = this.registry.getSchema(handleId);
      const stype = `.foreign_${escapeIdentifier(schema.ctorName)}`;
      if (!seenSchemas.has(schema.schemaId)) {
        seenSchemas.add(schema.schemaId);
        lines.push(`stura ${stype}`);
        for (const f of schema.fields.values()) {
          lines.push(`  ${f.guestName}: ${f.type === "dynamic" ? "f64" : f.type}.`);
        }
        lines.push("fanmo stura.");
      }
      lines.push(`cnino ${stype} ${escapeIdentifier(name)} .garbage .collectible false.`);
    }
    for (const fn of this._functions.values()) {
      const gname = `.${escapeIdentifier(fn.name)}`;
      const params = fn.parameters.map((p) => `.${escapeIdentifier(p.name)} du ${p.type || "f64"}`).join(" e ");
      const ret = fn.returns === "void" ? "noda" : fn.returns === "dynamic" ? "f64" : fn.returns;
      lines.push(`fancu ${gname} sepi ${params} jalge ${ret} gasnu xruti ${ret === "noda" ? "noda" : "0"}. fanmo fancu.`);
    }
    return lines.join("\n");
  }

  async _getWasmFactory() {
    if (this._wasmFactory) return this._wasmFactory;
    if (typeof this.wasmLoader === "function") {
      this._wasmFactory = await this.wasmLoader();
      return this._wasmFactory;
    }
    try {
      const mod = await import("../../../docs/assets/jbocc.js");
      this._wasmFactory = mod.default || mod;
      return this._wasmFactory;
    } catch (_) {
      return null;
    }
  }

  async load(source) {
    this._assertAlive("load");
    if (typeof source !== "string") {
      throw new JboccError(ErrorCodes.TYPE_MISMATCH, "VM source must be a string", {
        vmId: this.id,
        operation: "load",
      });
    }
    this._source = source;
    this._loaded = true;
    return { loaded: true, declarations: this.generateDeclarations() };
  }

  async run(extraArgs = []) {
    this._assertAlive("run");
    if (!this._loaded) {
      throw new JboccError(ErrorCodes.LIFECYCLE_ERROR, "Call vm.load(source) before vm.run()", {
        vmId: this.id,
        operation: "run",
      });
    }
    if (this._inEntry) {
      throw new JboccError(ErrorCodes.REENTRANCY_ERROR, "Reentrant VM entry is not allowed", {
        vmId: this.id,
        operation: "run",
      });
    }
    this._inEntry = true;
    try {
      const factory = await this._getWasmFactory();
      if (!factory) {
        const err = new JboccError(
          ErrorCodes.LIFECYCLE_ERROR,
          "jbocc.wasm compiler module is unavailable; pass wasmLoader or build docs/assets/jbocc.wasm",
          { vmId: this.id, operation: "run" }
        );
        this.onDiagnostic(err);
        throw err;
      }
      let stdout = "";
      let stderr = "";
      const mod = await factory({
        print: (line) => {
          stdout += line + "\n";
          this.onOutput(line);
        },
        printErr: (line) => {
          stderr += line + "\n";
          this.onDiagnostic({ vmId: this.id, message: line });
        },
      });
      const args = ["--max-memory", String(this.limits.maxMemoryBytes)];
      if (this.language && this.language !== "jbo") args.push("-il", this.language);
      args.push(...extraArgs, "--run", "--eval", this._source);
      let exitCode = 0;
      try {
        exitCode = mod.callMain(args) || 0;
      } catch (e) {
        exitCode = typeof e?.status === "number" ? e.status : 1;
      }
      return { stdout, stderr, exitCode };
    } finally {
      this._inEntry = false;
    }
  }

  async invoke(name, ...args) {
    this._assertAlive("invoke");
    if (this._inEntry) {
      throw new JboccError(ErrorCodes.REENTRANCY_ERROR, `Reentrant invoke('${name}') rejected`, {
        vmId: this.id,
        operation: "invoke",
        member: name,
      });
    }
    if (this._queuedCount >= this.limits.maxQueue) {
      throw new JboccError(ErrorCodes.RESOURCE_EXHAUSTION, `Hook queue overflow (max ${this.limits.maxQueue})`, {
        vmId: this.id,
        operation: "invoke",
        member: name,
      });
    }
    this._queuedCount++;
    const task = async () => {
      this._queuedCount--;
      this._assertAlive("invoke");
      const fn = this._functions.get(name);
      if (!fn) {
        throw new JboccError(ErrorCodes.MISSING_MEMBER, `Undefined function '${name}'`, {
          vmId: this.id,
          operation: "invoke",
          member: name,
        });
      }
      const checkedArgs = fn.parameters.length
        ? fn.parameters.map((p, i) =>
            validateValue(args[i], p.type, { vmId: this.id, operation: "invoke", member: name })
          )
        : args;
      this._inEntry = true;
      try {
        let res = fn.handler(...checkedArgs);
        if (res && typeof res.then === "function") {
          res = await res;
        }
        return fn.returns === "void"
          ? undefined
          : validateValue(res, fn.returns, { vmId: this.id, operation: "invoke", member: name });
      } catch (cause) {
        if (cause instanceof JboccError) throw cause;
        throw new JboccError(ErrorCodes.HOST_EXCEPTION, `Exception in '${name}': ${cause?.message ?? cause}`, {
          vmId: this.id,
          operation: "invoke",
          member: name,
          cause,
        });
      } finally {
        this._inEntry = false;
      }
    };
    const next = this._queue.then(task, task);
    this._queue = next.catch(() => {});
    return next;
  }

  /** Cooperative continuous scheduling that yields to the host event loop. */
  start(tickFn) {
    this._assertAlive("start");
    if (this._running) return;
    this._running = true;
    const step = async () => {
      if (!this._running || this._disposed) return;
      try {
        if (typeof tickFn === "function") await tickFn(this);
      } catch (err) {
        this.onDiagnostic(err);
      }
      if (this._running && !this._disposed) {
        this._sliceTimer = setTimeout(step, 0);
      }
    };
    this._sliceTimer = setTimeout(step, 0);
  }

  stop() {
    this._running = false;
    if (this._sliceTimer !== null) {
      clearTimeout(this._sliceTimer);
      this._sliceTimer = null;
    }
  }

  onEvent(target, eventName, handler) {
    this._assertAlive("onEvent");
    target.addEventListener(eventName, handler);
    this._ownedListeners.push({ target, eventName, handler });
  }

  dispose() {
    if (this._disposed) return;
    this.stop();
    for (const { target, eventName, handler } of this._ownedListeners) {
      try { target.removeEventListener(eventName, handler); } catch (_) {}
    }
    this._ownedListeners.length = 0;
    this._functions.clear();
    for (const { handleId } of this._objects.values()) {
      this.registry.release(handleId);
    }
    this._objects.clear();
    if (this._ownsRegistry) this.registry.dispose();
    this._guestState.clear();
    this._disposed = true;
  }
}
