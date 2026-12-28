// The page's background: a ring world among stars, calculated here ray by ray. No pictures, nothing from any game.
(function () {
	const c = document.getElementById('sky'), g = c.getContext('2d');
	const rnd = (x, y) => { let n = Math.imul(x, 374761393) + Math.imul(y, 668265263) | 0; n = Math.imul(n ^ n >>> 13, 1274126177); return ((n ^ n >>> 16) >>> 0) / 4294967296; };
	const noise = (x, y, wrap) => { const i = Math.floor(x), j = Math.floor(y), s = t => t * t * (3 - 2 * t), u = s(x - i), v = s(y - j), a = (i % wrap + wrap) % wrap, b = (a + 1) % wrap;
		return (rnd(a, j) * (1 - u) + rnd(b, j) * u) * (1 - v) + (rnd(a, j + 1) * (1 - u) + rnd(b, j + 1) * u) * v; };
	const land = (a, h, k, n) => { let s = 0, m = .5; for (; n--; k *= 2, m /= 2) s += m * noise(a * k, h * k + k, k); return s; };		// a: once around is 1
	const mix = (p, q, t) => p.map((x, i) => x + (q[i] - x) * t), clamp = t => t < 0 ? 0 : t > 1 ? 1 : t;
	const norm = v => { const l = Math.hypot(...v); return v.map(x => x / l); }, cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]], dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
	let turn = 0;
	function draw() {
		const mine = ++turn, tall = matchMedia('(max-width:999px) and (min-height:501px)').matches, W = c.clientWidth, H = c.clientHeight, f = Math.min(devicePixelRatio || 1, Math.sqrt((tall ? 8e5 : 1.3e6) / (W * H))), w = Math.round(W * f), h = Math.round(H * f), im = g.createImageData(w, h), d = im.data, dot1 = Math.max(1, Math.round(f));
		const wide = Math.min(W, 620) * f, HALF = .1, FLAT = HALF / 6.283185, eye = [0, 0, -2.3], axis = norm(tall ? [.24, .95, -.17] : [.80, .30, -.52]), ex = norm(cross([0, 1, 0], axis)), ey = cross(axis, ex), sun = norm([-.75, .5, -.55]);
		const zoom = tall ? .83 * wide : 1.12 * Math.min(h, w * .53), cx = w * (tall ? .5 : W < 1000 ? .87 : .765), cy = tall ? .23 * wide : h * .5, o = [dot(eye, ex), dot(eye, ey), dot(eye, axis)];
		function row(y) { for (let x = 0; x < w; x++) {
			const q = 4 * (y * w + x), gx = x / w - .75, gy = y / h - .2, glow = Math.max(0, 1 - Math.sqrt(gx * gx + gy * gy) * 1.3), k0 = glow * glow * .8;
			let p0 = 3 + 7 * k0, p1 = 6 + 22 * k0, p2 = 13 + 39 * k0;
			const st = rnd(Math.floor(x / dot1), Math.floor(y / dot1) + 7); if (st > .9988) [p0, p1, p2] = mix([p0, p1, p2], [205, 225, 255], (st - .9988) * 833 * .9);
			const rx = (x - cx) / zoom, ry = (cy - y) / zoom, rl = Math.sqrt(rx * rx + ry * ry + 1), v = [(rx * ex[0] + ry * ex[1] + ex[2]) / rl, (rx * ey[0] + ry * ey[1] + ey[2]) / rl, (rx * axis[0] + ry * axis[1] + axis[2]) / rl];
			const A = v[0] * v[0] + v[1] * v[1], B = o[0] * v[0] + o[1] * v[1], D = B * B - A * (o[0] * o[0] + o[1] * o[1] - 1);
			if (D > 0) for (const s of [1, -1]) {		// the far wall first, then the near one over it
				const t = (-B + s * Math.sqrt(D)) / A; if (t < .02) continue;
				const X = o[0] + t * v[0], Y = o[1] + t * v[1], Z = o[2] + t * v[2], foot = t / zoom * 1.2, edge = clamp((HALF - Math.abs(Z)) / foot + .5) * clamp(Math.sqrt(D) * zoom / 2); if (!edge) continue;
				const a = Math.atan2(Y, X) / 6.283185 + .5, z = Z / HALF, inside = X * v[0] + Y * v[1] > 0, n = ex.map((e, i) => (X * e + Y * ey[i]) * (inside ? -1 : 1)), lit = clamp(dot(n, sun) * .75 + .4); let k;
				if (Math.abs(z) > .93) k = mix([70, 84, 100], [150, 170, 190], lit);
				else if (inside) {
					const m = land(a, z * FLAT + 9, 60, 6), cl = land(a + .37, z * FLAT + 30, 90, 5);
					k = m < .47 ? mix([9, 44, 92], [28, 100, 150], clamp((m - .3) * 6)) : mix(mix([62, 98, 58], [150, 140, 96], clamp((m - .47) * 7)), [226, 232, 236], clamp((m - .62) * 9));
					k = mix(k, [232, 240, 248], clamp((cl - .52) * 5) * .85); k = k.map(e => e * (.12 + 1.0 * lit)); k = mix(k, [60, 140, 220], .12 + .2 * clamp(Math.abs(z) - .6));
				} else {
					const u = a * 220, plate = rnd(Math.floor(u), Math.floor(z * 4 + 9)), seam = Math.min(u % 1, 1 - u % 1) < .05 || Math.abs(z * 4 % 1) < .06;
					k = mix([18, 24, 32], [84, 98, 116], lit).map(e => e * (.75 + .35 * plate) * (seam ? .6 : 1)); if (plate > .985 && !seam) k = mix(k, [120, 200, 255], .5);
				}
				[p0, p1, p2] = mix([p0, p1, p2], k, edge);
			}
			d[q] = p0; d[q + 1] = p1; d[q + 2] = p2; d[q + 3] = 255;
		} }
		let y = 0;
		(function some() {		// a few rows at a time: the page stays usable while the picture is made
			if (mine !== turn) return;
			for (const end = performance.now() + 10; y < h && performance.now() < end; y++) row(y);
			if (y < h) return setTimeout(some);
			c.width = w; c.height = h; g.putImageData(im, 0, 0); c.className = 'on';
		})();
	}
	let wait, was = innerWidth; requestAnimationFrame(() => setTimeout(draw)); addEventListener('resize', () => { if (innerWidth === was) return; was = innerWidth; clearTimeout(wait); wait = setTimeout(draw, 150); });		// not when a phone hides its address bar
})();
