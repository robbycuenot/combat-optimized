// The page around patch.js. The patch (about 3 MB) is loaded only when somebody is about to use it.
(function () {
	const $ = id => document.getElementById(id), panel = $('panel');
	const say = (state, title, text = '', ...sums) => {
		panel.className = 'panel ' + state; $('hint').hidden = !!state; $('save').hidden = state !== 'done'; $('pick').textContent = state === 'done' ? 'Choose another file' : 'Choose default.xbe';
		const b = document.createElement('strong'); b.textContent = title; $('say').textContent = ''; $('say').append(b, text, ...sums.map(s => { const c = document.createElement('code'); c.textContent = s; return c; }));
	};
	let loading, url, turn = 0;
	const load = () => loading || (loading = new Promise((ok, no) => {
		const s = document.createElement('script'), fail = () => { loading = null; s.remove(); no(new Error('no patch')); }; s.src = 'patch-data.js'; s.onerror = fail;
		s.onload = () => { if (!window.PATCH) return fail(); $('version').textContent = ' ' + PATCH.version; $('before').textContent = PATCH.from_sha256; $('after').textContent = PATCH.to_sha256; ok(PATCH); };
		document.head.append(s);
	}));
	const early = () => load().catch(() => {}), painted = () => new Promise(ok => setTimeout(ok, 30));

	async function take(file) {
		if (!file) return;
		const mine = ++turn, tell = (...a) => { if (mine === turn) say(...a); };
		if (url) URL.revokeObjectURL(url); url = null;
		if (!window.DecompressionStream || !window.crypto || !crypto.subtle) return tell('bad', 'This browser is too old: use a current Chrome, Edge, Firefox or Safari.');
		if (file.size > 64e6) return tell('bad', 'This file is far too large: choose default.xbe, not a disc image.');
		let bytes, patch, r;
		tell('busy', 'Checking…');
		try { bytes = await file.arrayBuffer(); } catch { return tell('bad', 'This could not be read: choose the file default.xbe, not its folder.'); }
		if (!bytes.byteLength) return tell('bad', 'This file is empty: copy default.xbe from the Xbox again.');
		try { patch = await load(); } catch { return tell('bad', 'The patch could not be loaded: check your connection, then choose the file again.'); }
		try { r = await CombatPatch.run(patch, bytes, () => { tell('busy', 'Patching…'); return painted(); }); } catch (e) { console.error(e); return tell('bad', 'Patching failed: reload the page and try again.'); }
		if (mine !== turn) return;
		if (r.ok) { url = URL.createObjectURL(new Blob([r.bytes], { type: 'application/octet-stream' })); $('save').href = url; tell('done', 'Done and checked.', 'Save it, then follow the three steps.'); $('save').focus({ preventScroll: true }); }
		else if (r.why === 'patched') tell('bad', 'This file is already patched with this version.');
		else if (r.why === 'not-xbe') tell('bad', 'This is not an Xbox program: choose default.xbe from the game\'s folder.');
		else if (r.why === 'cut') tell('bad', 'This file is incomplete: copy default.xbe from the Xbox again.');
		else tell('bad', 'This is not the supported version, or it was already changed: choose your original default.xbe.', 'If this is your original, your version of the game is not supported yet.', 'SHA-256 needed: ' + patch.from_sha256, 'Yours: ' + r.sha);
	}

	$('file').onchange = e => { take(e.target.files[0]); e.target.value = ''; };
	for (const n of ['pointerenter', 'pointerdown', 'focusin']) $('drop').addEventListener(n, early);
	$('sums').addEventListener('toggle', () => { if ($('sums').open) load().catch(() => { $('before').textContent = $('after').textContent = 'Could not be loaded. Close and open this again.'; }); });

	const files = e => e.dataTransfer && [...e.dataTransfer.types].includes('Files'), over = on => document.body.classList.toggle('over', on);
	addEventListener('dragover', e => { if (files(e)) { e.preventDefault(); over(true); early(); } });
	addEventListener('dragleave', e => { if (!e.relatedTarget) over(false); });
	addEventListener('drop', e => { if (!files(e)) return; e.preventDefault(); over(false); const all = [...e.dataTransfer.files]; take(all.find(f => f.name.toLowerCase() === 'default.xbe') || all[0]); });
})();
