// Applies a patch made by make_patch.py. No libraries; works in the browser and in Node (tests).
(function (root) {
	const hex = b => Array.from(new Uint8Array(b), x => x.toString(16).padStart(2, '0')).join('');
	const sha256 = async b => hex(await crypto.subtle.digest('SHA-256', b));
	async function unzip(b64) {
		const raw = Uint8Array.from(atob(b64), c => c.charCodeAt(0));
		const s = new Blob([raw]).stream().pipeThrough(new DecompressionStream('gzip'));
		return new Uint8Array(await new Response(s).arrayBuffer());
	}
	function apply(ops, from, size) {
		const to = new Uint8Array(size); let p = 4, at = 0, last = 0;
		if (String.fromCharCode(...ops.subarray(0, 4)) !== 'COP1') throw new Error('The patch data is damaged.');
		const num = () => { let v = 0, m = 1, b; do { b = ops[p++]; if (b === undefined) throw new Error('The patch data is damaged.'); v += (b & 127) * m; m *= 128; } while (b > 127); return v; };
		while (at < size) {
			const lit = num(); if (p + lit > ops.length || at + lit > size) throw new Error('The patch data is damaged.');
			to.set(ops.subarray(p, p + lit), at); p += lit; at += lit;
			const copy = num();
			if (copy) {
				const d = num(), a = last + (d % 2 ? -(d + 1) / 2 : d / 2);
				if (a < 0 || a + copy > from.length || at + copy > size) throw new Error('The patch data is damaged.');
				to.set(from.subarray(a, a + copy), at); at += copy; last = a + copy;
			}
		}
		return to;
	}
	function whole(b) {		// does the file hold every section its header names?
		const v = new DataView(b.buffer, b.byteOffset, b.byteLength), u = p => v.getUint32(p, true);
		try { for (let n = u(0x11c), p = u(0x120) - u(0x104); n--; p += 56) if (u(p + 12) + u(p + 16) > b.length) return false; return true; } catch { return false; }
	}
	const known = patch => [patch.from_sha256, ...(patch.from_also || [])];		// the originals it can be used on; the result is the same
	// working: called when the file is the right one and the work begins
	// -> { ok, bytes } or { ok: false, why: 'patched' | 'not-xbe' | 'cut' | 'version', sha }
	async function run(patch, buffer, working) {
		const from = new Uint8Array(buffer), sha = await sha256(from);
		if (sha === patch.to_sha256) return { ok: false, why: 'patched', sha };
		if (String.fromCharCode(...from.subarray(0, 4)) !== 'XBEH') return { ok: false, why: 'not-xbe', sha };
		if (!known(patch).includes(sha)) return { ok: false, why: whole(from) ? 'version' : 'cut', sha };
		if (working) await working();
		const bytes = apply(await unzip(patch.data), from, patch.to_size);
		if (await sha256(bytes) !== patch.to_sha256) throw new Error('The result did not pass its check, so it was thrown away.');
		return { ok: true, bytes, sha };
	}
	root.CombatPatch = { run, known };
})(typeof window === 'undefined' ? globalThis : window);
