import { JboccError, ErrorCodes } from "./errors.js";
import { validateValue, isHostObject, escapeIdentifier } from "./convert.js";

const FORBIDDEN_MEMBERS = new Set([
  "constructor",
  "__proto__",
  "prototype",
  "__defineGetter__",
  "__defineSetter__",
  "__lookupGetter__",
  "__lookupSetter__",
]);

export class ForeignRegistry {
  constructor(opts = {}) {
    this.vmId = opts.vmId ?? null;
    this.maxHandles = opts.maxHandles ?? 4096;
    this._objectToId = new WeakMap();
    this._protoIds = new WeakMap();
    this._nextProtoId = 1;
    this._nextHandleId = 1;
    this._handles = new Map(); // id -> { id, obj, schemaId, schema, refCount, alive, policy }
    this._schemas = new Map(); // schemaId -> descriptor map
  }

  _protoId(obj) {
    const proto = Object.getPrototypeOf(obj);
    if (!proto) return 0;
    if (!this._protoIds.has(proto)) this._protoIds.set(proto, this._nextProtoId++);
    return this._protoIds.get(proto);
  }

  _isAllowed(name, policy) {
    if (typeof name === "symbol") return false;
    if (FORBIDDEN_MEMBERS.has(name)) return false;
    if (policy && Array.isArray(policy.deny) && policy.deny.includes(name)) return false;
    if (policy && Array.isArray(policy.allow) && !policy.allow.includes(name)) return false;
    return true;
  }

  /**
   * Enumerate own properties and prototype methods WITHOUT invoking getters.
   */
  _discoverSchema(obj, policy) {
    const protoId = this._protoId(obj);
    const fields = new Map();
    const methods = new Map();

    // Own properties (inspect descriptors without invoking getters!)
    for (const key of Object.getOwnPropertyNames(obj)) {
      if (!this._isAllowed(key, policy)) continue;
      const desc = Object.getOwnPropertyDescriptor(obj, key);
      if (!desc) continue;
      if (typeof desc.value === "function" && !desc.get && !desc.set) {
        methods.set(key, { name: key, guestName: escapeIdentifier(key) });
      } else {
        const hasGetter = typeof desc.get === "function";
        const hasSetter = typeof desc.set === "function";
        const writable = hasGetter || hasSetter ? hasSetter : Boolean(desc.writable);
        fields.set(key, {
          name: key,
          guestName: escapeIdentifier(key),
          writable: policy && policy.readOnly ? false : writable,
          isAccessor: hasGetter || hasSetter,
          hasGetter,
          hasSetter,
          type: (policy && policy.fieldTypes && policy.fieldTypes[key]) || "dynamic",
        });
      }
    }

    // Prototype methods & accessors (stopping before Object.prototype internals)
    let proto = Object.getPrototypeOf(obj);
    while (proto && proto !== Object.prototype && proto !== Function.prototype) {
      for (const key of Object.getOwnPropertyNames(proto)) {
        if (!this._isAllowed(key, policy)) continue;
        if (fields.has(key) || methods.has(key)) continue;
        const desc = Object.getOwnPropertyDescriptor(proto, key);
        if (!desc) continue;
        if (typeof desc.value === "function" && !desc.get && !desc.set) {
          methods.set(key, { name: key, guestName: escapeIdentifier(key) });
        } else if (desc.get || desc.set) {
          fields.set(key, {
            name: key,
            guestName: escapeIdentifier(key),
            writable: policy && policy.readOnly ? false : typeof desc.set === "function",
            isAccessor: true,
            hasGetter: typeof desc.get === "function",
            hasSetter: typeof desc.set === "function",
            type: (policy && policy.fieldTypes && policy.fieldTypes[key]) || "dynamic",
          });
        }
      }
      proto = Object.getPrototypeOf(proto);
    }

    const shapeKey = [
      `p${protoId}`,
      ...Array.from(fields.keys()).sort().map((k) => `f:${k}`),
      ...Array.from(methods.keys()).sort().map((k) => `m:${k}`),
    ].join("|");

    if (!this._schemas.has(shapeKey)) {
      this._schemas.set(shapeKey, {
        schemaId: shapeKey,
        ctorName: (obj.constructor && obj.constructor.name) || "Object",
        fields,
        methods,
      });
    }
    return this._schemas.get(shapeKey);
  }

  register(obj, policy = {}) {
    if (!isHostObject(obj)) {
      throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Cannot register non-object value as foreign struct`, {
        vmId: this.vmId,
        operation: "register",
      });
    }
    // Preserve identity: repeated registration of same object returns same handle
    if (this._objectToId.has(obj)) {
      const existingId = this._objectToId.get(obj);
      const entry = this._handles.get(existingId);
      if (entry && entry.alive) {
        entry.refCount++;
        return entry.id;
      }
    }
    if (this._handles.size >= this.maxHandles) {
      throw new JboccError(ErrorCodes.RESOURCE_EXHAUSTION, `Foreign handle limit exceeded (${this.maxHandles})`, {
        vmId: this.vmId,
        operation: "register",
      });
    }
    const schema = this._discoverSchema(obj, policy);
    const id = this._nextHandleId++;
    const entry = {
      id,
      obj,
      schemaId: schema.schemaId,
      schema,
      refCount: 1,
      alive: true,
      policy,
    };
    this._objectToId.set(obj, id);
    this._handles.set(id, entry);
    return id;
  }

  _requireEntry(handleId, operation) {
    const entry = this._handles.get(handleId);
    if (!entry || !entry.alive) {
      throw new JboccError(ErrorCodes.INVALID_HANDLE, `Invalid or stale foreign handle: ${handleId}`, {
        vmId: this.vmId,
        operation,
      });
    }
    return entry;
  }

  getObject(handleId) {
    return this._requireEntry(handleId, "getObject").obj;
  }

  getSchema(handleId) {
    return this._requireEntry(handleId, "getSchema").schema;
  }

  getField(handleId, member) {
    const entry = this._requireEntry(handleId, "getField");
    if (FORBIDDEN_MEMBERS.has(member) || !this._isAllowed(member, entry.policy)) {
      throw new JboccError(ErrorCodes.CAPABILITY_DENIED, `Access to '${member}' is denied`, {
        vmId: this.vmId,
        operation: "getField",
        member,
      });
    }
    if (!(member in entry.obj)) {
      throw new JboccError(ErrorCodes.MISSING_MEMBER, `Missing foreign field '${member}'`, {
        vmId: this.vmId,
        operation: "getField",
        member,
      });
    }
    let val;
    try {
      val = entry.obj[member];
    } catch (cause) {
      throw new JboccError(ErrorCodes.HOST_EXCEPTION, `Host exception reading '${member}': ${cause.message}`, {
        vmId: this.vmId,
        operation: "getField",
        member,
        cause,
      });
    }
    if (isHostObject(val) && typeof val !== "function") {
      return { kind: "handle", handle: this.register(val, entry.policy) };
    }
    return { kind: "value", value: val };
  }

  setField(handleId, member, value) {
    const entry = this._requireEntry(handleId, "setField");
    if (FORBIDDEN_MEMBERS.has(member) || !this._isAllowed(member, entry.policy)) {
      throw new JboccError(ErrorCodes.CAPABILITY_DENIED, `Write to '${member}' is denied`, {
        vmId: this.vmId,
        operation: "setField",
        member,
      });
    }
    if (entry.policy && entry.policy.readOnly) {
      throw new JboccError(ErrorCodes.READ_ONLY_WRITE, `Foreign object is read-only; cannot write '${member}'`, {
        vmId: this.vmId,
        operation: "setField",
        member,
      });
    }
    const fmeta = entry.schema.fields.get(member);
    if (fmeta && !fmeta.writable) {
      throw new JboccError(ErrorCodes.READ_ONLY_WRITE, `Foreign field '${member}' is read-only`, {
        vmId: this.vmId,
        operation: "setField",
        member,
      });
    }
    const coerced = validateValue(value, fmeta ? fmeta.type : "dynamic", {
      vmId: this.vmId,
      operation: "setField",
      member,
    });
    const unwrapped =
      coerced && typeof coerced === "object" && coerced.kind === "handle"
        ? this.getObject(coerced.handle)
        : coerced;
    try {
      entry.obj[member] = unwrapped;
    } catch (cause) {
      throw new JboccError(ErrorCodes.HOST_EXCEPTION, `Host exception writing '${member}': ${cause.message}`, {
        vmId: this.vmId,
        operation: "setField",
        member,
        cause,
      });
    }
    return true;
  }

  invokeMethod(handleId, member, args = []) {
    const entry = this._requireEntry(handleId, "invokeMethod");
    if (FORBIDDEN_MEMBERS.has(member) || !this._isAllowed(member, entry.policy)) {
      throw new JboccError(ErrorCodes.CAPABILITY_DENIED, `Call to '${member}' is denied`, {
        vmId: this.vmId,
        operation: "invokeMethod",
        member,
      });
    }
    const fn = entry.obj[member];
    if (typeof fn !== "function") {
      throw new JboccError(ErrorCodes.MISSING_MEMBER, `Missing foreign method '${member}'`, {
        vmId: this.vmId,
        operation: "invokeMethod",
        member,
      });
    }
    let result;
    try {
      result = fn.apply(entry.obj, args);
    } catch (cause) {
      throw new JboccError(ErrorCodes.HOST_EXCEPTION, `Host exception in '${member}()': ${cause.message}`, {
        vmId: this.vmId,
        operation: "invokeMethod",
        member,
        cause,
      });
    }
    if (result && typeof result.then === "function") {
      return result.then(
        (resolved) =>
          isHostObject(resolved) && typeof resolved !== "function"
            ? { kind: "handle", handle: this.register(resolved, entry.policy) }
            : resolved,
        (cause) => {
          throw new JboccError(ErrorCodes.HOST_EXCEPTION, `Async rejection in '${member}()': ${cause?.message ?? cause}`, {
            vmId: this.vmId,
            operation: "invokeMethod",
            member,
            cause,
          });
        }
      );
    }
    if (isHostObject(result) && typeof result !== "function") {
      return { kind: "handle", handle: this.register(result, entry.policy) };
    }
    return result;
  }

  release(handleId) {
    const entry = this._handles.get(handleId);
    if (!entry || !entry.alive) return false;
    entry.refCount--;
    if (entry.refCount <= 0) {
      entry.alive = false;
      this._handles.delete(handleId);
      this._objectToId.delete(entry.obj);
    }
    return true;
  }

  dispose() {
    for (const entry of this._handles.values()) {
      entry.alive = false;
    }
    this._handles.clear();
  }

  size() {
    return this._handles.size;
  }
}
