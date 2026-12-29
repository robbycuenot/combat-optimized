// node test.js patch-data.js original.xbe expected.xbe [another printing's original.xbe...]
const fs = require('fs');
const assert = require('assert');
globalThis.window = globalThis;
const [, , data, original, expected] = process.argv;
eval(fs.readFileSync(data, 'utf8'));
eval(fs.readFileSync(__dirname + '/patch.js', 'utf8'));
const { PATCH, CombatPatch: { run } } = window;

(async () => {
	const from = fs.readFileSync(original), to = fs.readFileSync(expected);

	const r = await run(PATCH, from);
	assert(r.ok && Buffer.compare(Buffer.from(r.bytes), to) === 0);
	console.log('right file: result identical');

	for (const f of process.argv.slice(5)) {
		const o = await run(PATCH, fs.readFileSync(f));
		assert(o.ok && o.sha !== r.sha && Buffer.compare(Buffer.from(o.bytes), to) === 0);
		console.log('another printing: result identical');
	}

	assert.equal((await run(PATCH, to)).why, 'patched');
	console.log('already patched: told so');

	const changed = Buffer.from(from);
	changed[5000] ^= 1;
	assert.equal((await run(PATCH, changed)).why, 'version');
	console.log('one byte changed: refused');

	for (const n of [4, 400, 5000, from.length >> 1]) assert.equal((await run(PATCH, from.subarray(0, n))).why, 'cut');
	assert.equal((await run(PATCH, to.subarray(0, to.length >> 1))).why, 'cut');
	console.log('cut short: refused');

	assert.equal((await run(PATCH, Buffer.from('hello world'))).why, 'not-xbe');
	assert.equal((await run(PATCH, Buffer.alloc(0))).why, 'not-xbe');
	console.log('not an xbe, empty: refused');

	const packed = Buffer.from(PATCH.data, 'base64');
	const half = { ...PATCH, data: packed.subarray(0, packed.length >> 1).toString('base64') };
	await assert.rejects(run(half, from));
	console.log('damaged patch: refused');

	const wrong = { ...PATCH, to_sha256: PATCH.to_sha256.replace(/./, c => c === '0' ? '1' : '0') };
	await assert.rejects(run(wrong, from), /did not pass/);
	console.log('wrong result: thrown away');
})().catch(e => { console.error('FAILED', e); process.exit(1); });
