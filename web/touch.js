// Touch controls. index.html has the keys and how they look.
// Part of No Gravity, web version, based on AstroMenace's web version.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Every finger is tracked on its own, and can slide from one key to another.
// A finger on the game's picture steers in a mission.
// The keys disappear as soon as a real keyboard is used, and come back with the next touch.

'use strict';

const Touch = (() => {
	// Bit numbers of the buttons: keep in sync with src/lt_web.cpp
	const BUTTONS = ['up', 'down', 'left', 'right', 'fire', 'weapon', 'thrust', 'turbo', 'lock', 'nav', 'pause'];
	const CORNERS = {
		upleft: ['up', 'left'],
		upright: ['up', 'right'],
		downleft: ['down', 'left'],
		downright: ['down', 'right'],
	};

	const byId = (id) => document.getElementById(id);
	const fingers = new Map();		// pointer id -> name of the key it's on, or null
	const drags = new Map();		// pointer id -> last position
	const ourTouches = new Set();	// touches on the picture that SDL shall not see
	let playing = false;
	let game = { buttons() {}, drag() {}, device() {} };

	function keyAt(x, y) {
		const key = document.elementFromPoint(x, y)?.closest('#touch .key');
		return key ? key.id : null;
	}

	function update() {
		const held = new Set();
		for (const name of fingers.values())
			(CORNERS[name] || [name]).forEach((key) => held.add(key));
		let bits = 0;
		BUTTONS.forEach((name, bit) => {
			byId(name).classList.toggle('held', held.has(name));
			if (held.has(name))
				bits |= 1 << bit;
		});
		game.buttons(bits);
	}

	function onKeyDown(event) {
		if (event.pointerType === 'mouse' && !document.body.classList.contains('touch'))
			return;
		event.preventDefault();
		fingers.set(event.pointerId, keyAt(event.clientX, event.clientY));
		// Without this, we'd only hear about the finger while it's on the key where it started.
		event.target.releasePointerCapture?.(event.pointerId);
		update();
	}

	function onPictureDown(event) {
		if (playing && event.pointerType !== 'mouse')
			drags.set(event.pointerId, { x: event.clientX, y: event.clientY });
	}

	function onMove(event) {
		const last = drags.get(event.pointerId);
		if (last) {
			const picture = byId('canvas').getBoundingClientRect();
			game.drag((event.clientX - last.x) / picture.width, (event.clientY - last.y) / picture.height);
			last.x = event.clientX;
			last.y = event.clientY;
		} else if (fingers.has(event.pointerId)) {
			event.preventDefault();
			fingers.set(event.pointerId, keyAt(event.clientX, event.clientY));
			update();
		}
	}

	function onUp(event) {
		drags.delete(event.pointerId);
		if (fingers.delete(event.pointerId))
			update();
	}

	function releaseAll() {
		fingers.clear();
		drags.clear();
		update();
	}

	// SDL makes mouse clicks out of touches. That's what the menus need, but in a mission the finger steers.
	function onPictureTouch(event) {
		const touches = [...event.changedTouches];
		if (event.type === 'touchstart' && playing)
			touches.forEach((touch) => ourTouches.add(touch.identifier));
		if (!touches.every((touch) => ourTouches.has(touch.identifier)))
			return;
		event.preventDefault();
		event.stopPropagation();
		if (event.type === 'touchend' || event.type === 'touchcancel')
			touches.forEach((touch) => ourTouches.delete(touch.identifier));
	}

	return {
		init(functions) {
			game = functions;
			byId('touch').addEventListener('pointerdown', onKeyDown);
			byId('view').addEventListener('pointerdown', onPictureDown);
			for (const type of ['touchstart', 'touchmove', 'touchend', 'touchcancel'])
				byId('view').addEventListener(type, onPictureTouch, { capture: true, passive: false });
			window.addEventListener('pointermove', onMove, { passive: false });
			window.addEventListener('pointerup', onUp);
			window.addEventListener('pointercancel', onUp);
			window.addEventListener('blur', releaseAll);
			window.addEventListener('contextmenu', (event) => event.preventDefault());
		},

		// See WebLayout in src/lt_web.h
		setLayout(layout) {
			playing = layout === 1;
			document.body.classList.toggle('game', playing);
			releaseAll();			// or the key that opened the menu would stay held
		},

		setDevice(touch) {
			if (document.body.classList.contains('touch') !== touch) {
				document.body.classList.toggle('touch', touch);
				game.device(touch ? 1 : 0);
			}
		},
	};
})();

// Which device is in use? Known before the game starts, so that the page starts out right.
if (matchMedia('(pointer: coarse)').matches)
	document.body.classList.add('touch');
window.addEventListener('pointerdown', (event) => {
	if (event.pointerType === 'touch')
		Touch.setDevice(true);
}, true);
window.addEventListener('keydown', (event) => {
	if (!event.target.closest?.('#name'))		// (that's the keyboard on the screen)
		Touch.setDevice(false);
}, true);
