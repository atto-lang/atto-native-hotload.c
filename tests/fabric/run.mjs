// From the repo root: node tests/fabric/run.mjs
// Linux with /proc, executable memfd, C17, OpenSSL 3 development files and Node 20+.
// Local trusted test processes only. The ephemeral key signs raw fixture bytes.
// This does not qualify a production manifest, tenant isolation or Atto guests.
import assert from 'node:assert/strict';
import { spawn, execFileSync } from 'node:child_process';
import { createHash, generateKeyPairSync, sign } from 'node:crypto';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { createInterface } from 'node:readline';

const dir = mkdtempSync(join(tmpdir(), 'fabric-'));
const host = join(dir, 'host');
const modulePath = join(dir, 'counter.so');
const { publicKey, privateKey } = generateKeyPairSync('ed25519');
const key = Buffer.from(publicKey.export({ format: 'jwk' }).x, 'base64url');
const children = [];
function compile(output, args, input) {
  execFileSync(process.env.CC || 'cc', [
    '-std=c17', '-Wall', '-Wextra', '-Werror', '-Iinclude', ...args, '-o', output
  ], { input, timeout: 30000 });
}

async function start() {
  const child = spawn(host, [], { stdio: ['pipe', 'pipe', 'inherit'], timeout: 30000 });
  children.push(child);
  const exit = new Promise(resolve => {
    child.on('error', resolve);
    child.on('close', (code, signal) => resolve(signal ?? code));
  });
  child.stdin.on('error', () => child.kill());
  const lines = createInterface({ input: child.stdout })[Symbol.asyncIterator]();
  child.stdin.write(key);
  assert.equal((await lines.next()).value, 'ready ' + child.pid);
  return { child, lines, exit };
}

async function test({ child, lines, exit }, image) {
  function send(bytes, signature) {
    const size = Buffer.alloc(4);
    size.writeUInt32BE(bytes.length);
    child.stdin.write(Buffer.concat([size, signature, bytes]));
  }
  const signature = sign(null, image, privateKey);
  const changed = Buffer.from(image);
  changed[changed.length - 1] ^= 1;
  send(changed, signature);
  assert.equal((await lines.next()).value, 'denied');
  send(image, sign(null, image, generateKeyPairSync('ed25519').privateKey));
  assert.equal((await lines.next()).value, 'denied');
  send(image, signature);
  child.stdin.end();
  assert.equal((await lines.next()).value, 'retired ' + child.pid);
  assert.equal(await exit, 0);
}

try {
  compile(host, ['tests/fabric/host.c', 'src/core/atto_image.c',
    'src/core/atto_image_admission.c', 'src/generation/atto_generation.c', '-ldl', '-lcrypto']);
  const hosts = await Promise.all(Array.from({ length: 3 }, start));
  // No module exists until all three hosts have reported readiness.
  compile(modulePath, ['-shared', '-fPIC', '-x', 'c', '-'], `
    #include "atto_image.h"
    const atto_image_descriptor_v1 fixture_descriptor = {
      ATTO_IMAGE_MAGIC_V1, ATTO_IMAGE_ABI_V1, 1, 11, 22, 0, 33
    };
    uint64_t increment(uint64_t value) { return value + 1; }
  `);
  const image = readFileSync(modulePath);
  await Promise.all(hosts.map(h => test(h, image)));
  console.log(JSON.stringify({ scope: 'HOST_NATIVE_ONLY', pids: children.map(c => c.pid),
    sha256: createHash('sha256').update(image).digest('hex') }));
} finally {
  for (const child of children) if (child.exitCode === null) child.kill();
  rmSync(dir, { recursive: true, force: true });
}
