// node test.js patch-data.js original.xbe expected.xbe
const fs = require('fs'), assert = require('assert'); globalThis.window = globalThis;
const [,, data, a, b] = process.argv; eval(fs.readFileSync(data, 'utf8')); eval(fs.readFileSync(__dirname + '/patch.js', 'utf8'));
(async () => {
	const A = fs.readFileSync(a), B = fs.readFileSync(b), P = window.PATCH, run = window.CombatPatch.run;
	const r = await run(P, A); assert(r.ok && Buffer.compare(Buffer.from(r.bytes), B) === 0); console.log('right file: result identical');
	assert.equal((await run(P, B)).why, 'patched'); console.log('already patched: told so');
	const C = Buffer.from(A); C[5000] ^= 1; assert.equal((await run(P, C)).why, 'version'); console.log('one byte changed: refused');
	for (const n of [4, 400, 5000, A.length >> 1]) assert.equal((await run(P, A.subarray(0, n))).why, 'cut'); assert.equal((await run(P, B.subarray(0, B.length >> 1))).why, 'cut'); console.log('cut short: refused');
	assert.equal((await run(P, Buffer.from('hello world'))).why, 'not-xbe'); assert.equal((await run(P, Buffer.alloc(0))).why, 'not-xbe'); console.log('not an xbe, empty: refused');
	const z = Buffer.from(P.data, 'base64'), D = { ...P, data: z.subarray(0, z.length >> 1).toString('base64') }; await assert.rejects(run(D, A)); console.log('damaged patch: refused');
	const w = { ...P, to_sha256: P.to_sha256.replace(/./, c => c === '0' ? '1' : '0') }; await assert.rejects(run(w, A), /did not pass/); console.log('wrong result: thrown away');
})().catch(e => { console.error('FAILED', e); process.exit(1); });
