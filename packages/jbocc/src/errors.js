export class JboccError extends Error {
  constructor(code, message, details = {}) {
    super(message);
    this.name = "JboccError";
    this.code = code;
    this.vmId = details.vmId ?? null;
    this.operation = details.operation ?? null;
    this.member = details.member ?? null;
    this.location = details.location ?? null;
    this.cause = details.cause ?? undefined;
  }
}

export const ErrorCodes = Object.freeze({
  MISSING_MEMBER: "MISSING_MEMBER",
  READ_ONLY_WRITE: "READ_ONLY_WRITE",
  INVALID_HANDLE: "INVALID_HANDLE",
  TYPE_MISMATCH: "TYPE_MISMATCH",
  HOST_EXCEPTION: "HOST_EXCEPTION",
  RESOURCE_EXHAUSTION: "RESOURCE_EXHAUSTION",
  LIFECYCLE_ERROR: "LIFECYCLE_ERROR",
  COLLISION: "COLLISION",
  CAPABILITY_DENIED: "CAPABILITY_DENIED",
  REENTRANCY_ERROR: "REENTRANCY_ERROR",
  UNSUPPORTED_EXOTIC: "UNSUPPORTED_EXOTIC",
});
