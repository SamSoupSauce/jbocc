import { readFile } from "node:fs/promises";
const { instance } = await WebAssembly.instantiate(await readFile(process.argv[2]), {
  env: { write(offset, size) {
    process.stdout.write(Buffer.from(instance.exports.memory.buffer, offset, size));
  } }
});
instance.exports.run();
