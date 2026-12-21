import { JboccError, ErrorCodes } from "./errors.js";

const INT_RANGES = {
  i8: [-128n, 127n],
  i16: [-32768n, 32767n],
  i32: [-2147483648n, 2147483647n],
  i64: [-9223372036854775808n, 9223372036854775807n],
  u8: [0n, 255n],
  u16: [0n, 65535n],
  u32: [0n, 4294967295n],
  u64: [0n, 18446744073709551615n],
};

export function validateValue(value, expectedType, ctx = {}) {
  if (!expectedType || expectedType === "any" || expectedType === "dynamic") {
    return value;
  }
  switch (expectedType) {
    case "void":
    case "noda":
      if (value === undefined) return undefined;
      throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Expected void, got ${typeof value}`, ctx);
    case "null":
      if (value === null) return null;
      throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Expected null, got ${typeof value}`, ctx);
    case "undefined":
      if (value === undefined) return undefined;
      throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Expected undefined, got ${typeof value}`, ctx);
    case "bool":
    case "boolean":
    case "jetnu":
      if (typeof value === "boolean") return value;
      throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Expected boolean, got ${typeof value}`, ctx);
    case "str":
    case "string":
    case "lerfu":
      if (typeof value === "string") return value;
      throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Expected string, got ${typeof value}`, ctx);
    case "bigint":
      if (typeof value === "bigint") return value;
      if (typeof value === "number" && Number.isSafeInteger(value)) return BigInt(value);
      throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Expected bigint or safe integer, got ${typeof value}`, ctx);
    case "number":
    case "namcu":
    case "f32":
    case "f64":
      if (typeof value === "number" && Number.isFinite(value)) return value;
      throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Expected finite number, got ${String(value)}`, ctx);
    default:
      if (Object.prototype.hasOwnProperty.call(INT_RANGES, expectedType)) {
        const [min, max] = INT_RANGES[expectedType];
        let bi;
        if (typeof value === "bigint") {
          bi = value;
        } else if (typeof value === "number") {
          if (!Number.isFinite(value) || !Number.isInteger(value)) {
            throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Expected integer for ${expectedType}, got ${value}`, ctx);
          }
          if (!Number.isSafeInteger(value)) {
            throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Unsafe integer for ${expectedType}: ${value}`, ctx);
          }
          bi = BigInt(value);
        } else {
          throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Expected integer for ${expectedType}, got ${typeof value}`, ctx);
        }
        if (bi < min || bi > max) {
          throw new JboccError(ErrorCodes.TYPE_MISMATCH, `Integer ${bi} out of range for ${expectedType} [${min}, ${max}]`, ctx);
        }
        return typeof value === "bigint" ? bi : Number(bi);
      }
      return value;
  }
}

export function isHostObject(val) {
  return val !== null && (typeof val === "object" || typeof val === "function");
}

export function escapeIdentifier(name) {
  return String(name).replace(/[^A-Za-z0-9_]/g, (ch) => `_u${ch.charCodeAt(0).toString(16)}_`);
}

export function unescapeIdentifier(escaped) {
  return String(escaped).replace(/_u([0-9a-f]+)_/g, (_, hex) => String.fromCharCode(parseInt(hex, 16)));
}
