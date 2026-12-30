// The page around patch.js. The patch (about 3 MB) is loaded only when somebody is about to use it.
(function () {
	const $ = id => document.getElementById(id), panel = $('panel');
	const say = (state, title, text = '', ...sums) => {
		panel.className = 'panel ' + state; $('hint').hidden = !!state; $('save').hidden = state !== 'done'; $('pick').textContent = state === 'done' ? 'Choose another file' : 'Choose default.xbe';
		const b = document.createElement('strong'); b.textContent = title; $('say').textContent = ''; $('say').append(b, text, ...sums.map(s => { const c = document.createElement('code'); c.textContent = s; return c; }));
	};
	// versions.js: the versions there are, newest first, made when the page is published. Without it there is only the newest, patch-data.js
	const versions = window.VERSIONS || [], loading = {};
	let url, last, turn = 0, chosen = versions[0] || '';
	const load = (v = chosen) => {
		return loading[v] || (loading[v] = new Promise((ok, no) => {
			const s = document.createElement('script'), fail = () => { delete loading[v]; s.remove(); no(new Error('no patch')); }; s.src = v ? 'patch-' + v + '.js' : 'patch-data.js'; s.onerror = fail;
			s.onload = () => { const p = window.PATCH; window.PATCH = null; if (!p || v && p.version !== v) return fail(); ok(p); };
			document.head.append(s);
		}));
	};
	// the discs by the start of their SHA-256, oldest first
	const discs = [['ed3a8e96', 'Original, 2001'], ['e0eca392', 'Rev 1, 2002'], ['4094e994', 'Rev 2, 2003']];
	const place = sha => (discs.findIndex(d => sha.startsWith(d[0])) + 1) || discs.length + 1;
	const sums = async () => {
		const v = chosen, line = (...parts) => { const p = document.createElement('p'); p.append(...parts); return p; };
		const show = (before, after, version) => { if (v === chosen) { $('before').replaceChildren(...before); $('after').textContent = after; $('patched').textContent = version; } };
		show([line('Loading…')], 'Loading…', '');
		try {
			const p = await load();
			show(CombatPatch.known(p).sort((a, b) => place(a) - place(b)).map(sha => {
				const code = document.createElement('code'); code.textContent = sha;
				return line((discs[place(sha) - 1] || [, 'Another disc'])[1], document.createElement('br'), code);
			}), p.to_sha256, ' with ' + p.version);
		} catch { show([line('Could not be loaded. Close and open this again.')], '', ''); }
	};
	// notes.js: the release notes, made by notes.py when the page is published: words with a few kinds of formatting, never HTML
	const tags = { b: 'strong', i: 'em', c: 'code', s: 's' };
	const span = s => {
		if (typeof s === 'string') return s;
		let e = s[1];
		for (const k of [...s[0]].reverse()) {
			let o;
			if (k === 'a') { if (!/^https:\/\//.test(s[2])) continue; o = document.createElement('a'); o.href = s[2]; } else if (tags[k]) o = document.createElement(tags[k]); else continue;
			o.append(e); e = o;
		}
		return e;
	};
	const notes = v => {
		const n = (window.NOTES || []).find(n => n.version === v), box = $('notes'); let list, table;
		$('news').hidden = !n; $('newsof').textContent = v; box.textContent = '';
		for (const [kind, depth, spans] of n ? n.blocks : []) {
			if (kind === 't') {
				if (!table) box.append(table = document.createElement('table'));
				const row = table.insertRow(); list = null;
				for (const c of spans) { const e = document.createElement(depth ? 'th' : 'td'); e.append(...c.map(span)); row.append(e); }
				continue;
			}
			table = null;
			const item = kind === 'li' || kind === 'n', e = document.createElement(item ? 'li' : kind === 'h' ? 'h2' : kind === 'pre' ? 'pre' : 'p');
			if (depth) e.className = 'in' + depth;
			if (kind === 'n') e.classList.add('n');
			e.append(...spans.map(span));
			if (!item) { list = null; box.append(e); continue; }
			if (!list) box.append(list = document.createElement('ul'));
			list.append(e);
		}
	};
	const choose = v => {
		chosen = v; $('version').textContent = v && ' ' + v; $('old').textContent = v === versions[0] ? '' : 'Older. The newest is ' + versions[0] + '.';
		notes(v);
		if ($('sums').open) sums();
	};
	// counts visits and finished patches without cookies; nothing of the file is sent. Only on the real page, not in copies of it
	const count = path => {
		if (location.hostname !== 'combat-optimized.cuenot.io' || navigator.webdriver) return;
		try { navigator.sendBeacon('https://cuenot.io/api/event', JSON.stringify({ s: 'combat-optimized', u: path, r: document.referrer, w: innerWidth, q: location.search })); } catch {}
	}, counted = {};
	count('/');
	const early = () => load().catch(() => {}), painted = () => new Promise(ok => setTimeout(ok, 30));

	async function take(file) {
		if (!file) return;
		last = file;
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
		let newest; // an older version may not know this printing of the disc yet
		if (r.why === 'version' && chosen !== versions[0]) try { newest = CombatPatch.known(await load(versions[0])).includes(r.sha); } catch {}
		if (mine !== turn) return;
		if (r.ok) { url = URL.createObjectURL(new Blob([r.bytes], { type: 'application/octet-stream' })); $('save').href = url; tell('done', 'Version ' + patch.version + ' is done and checked.', 'Save it, then follow the steps below.'); $('save').focus({ preventScroll: true }); if (!counted[patch.version]) { counted[patch.version] = true; count('/patched/' + patch.version); } }
		else if (r.why === 'patched') tell('bad', 'This file is already patched with this version.');
		else if (r.why === 'not-xbe') tell('bad', 'This is not an Xbox program: choose default.xbe from the game\'s folder.');
		else if (r.why === 'cut') tell('bad', 'This file is incomplete: copy default.xbe from the Xbox again.');
		else if (newest) tell('bad', 'Version ' + patch.version + ' does not support your printing of the disc yet: choose ' + versions[0] + '.');
		else tell('bad', 'This is not a supported version, or it was already changed: choose your original default.xbe.', 'Only the USA version of the game is supported.', 'Yours, SHA-256: ' + r.sha);
	}

	$('file').onchange = e => { take(e.target.files[0]); e.target.value = ''; };
	for (const n of ['pointerenter', 'pointerdown', 'focusin']) $('drop').addEventListener(n, early);
	$('sums').addEventListener('toggle', () => { if ($('sums').open) sums(); });
	for (const v of versions) $('versions').append(new Option(v + (v === versions[0] ? ' (newest)' : ''), v));
	$('which').hidden = !versions.length;
	$('versions').value = chosen; // some browsers keep the choice of the last visit
	choose(chosen);
	$('versions').onchange = e => { choose(e.target.value); if (last) take(last); }; // the file is there already: patched again

	const files = e => e.dataTransfer && [...e.dataTransfer.types].includes('Files'), over = on => document.body.classList.toggle('over', on);
	addEventListener('dragover', e => { if (files(e)) { e.preventDefault(); over(true); early(); } });
	addEventListener('dragleave', e => { if (!e.relatedTarget) over(false); });
	addEventListener('drop', e => { if (!files(e)) return; e.preventDefault(); over(false); const all = [...e.dataTransfer.files]; take(all.find(f => f.name.toLowerCase() === 'default.xbe') || all[0]); });
})();
