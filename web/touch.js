// Touch controls. index.html has the keys and how they look.
// Part of No Gravity, web version, based on AstroMenace's web version.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Every finger is tracked on its own, and can slide from one key to another.
// The stick steers in a mission, the further the faster. In menus, it's the arrow keys.
// A finger on the game's picture is a mouse click in menus, and does nothing in a mission.
// The keys disappear as soon as a real keyboard is used, and come back with the next touch.

'use strict';

const Touch = (() => {
	// Bit numbers of the buttons: keep in sync with src/lt_web.cpp
	const BUTTONS = ['up', 'down', 'left', 'right', 'fire', 'weapon', 'thrust', 'turbo', 'lock', 'nav', 'pause'];
	const TRAVEL = 0.34;			// how far the knob moves, in parts of the stick's size
	const DEAD_ZONE = 0.1;

	const byId = (id) => document.getElementById(id);
	const fingers = new Map();		// pointer id -> name of the key it's on, or null
	const stick = { finger: null, arrow: null };	// pointer id, and the arrow key it holds in menus
	const ourTouches = new Set();	// touches on the picture that SDL shall not see
	let playing = false;
	let game = { buttons() {}, steer() {}, device() {} };

	function keyAt(x, y) {
		const key = document.elementFromPoint(x, y)?.closest('#touch .key');
		return key ? key.id : null;
	}

	function update() {
		const held = new Set();
		for (const name of fingers.values())
			held.add(name);
		held.add(stick.arrow);
		let bits = 0;
		BUTTONS.forEach((name, bit) => {
			byId(name)?.classList.toggle('held', held.has(name));
			if (held.has(name))
				bits |= 1 << bit;
		});
		game.buttons(bits);
	}

	function moveStick(event) {
		const box = byId('stick').getBoundingClientRect();
		let x = (event.clientX - box.x - box.width / 2) / (box.width * TRAVEL);
		let y = (event.clientY - box.y - box.height / 2) / (box.height * TRAVEL);
		const length = Math.hypot(x, y);
		if (length > 1) {
			x /= length;
			y /= length;
		}
		setStick(x, y);
	}

	function setStick(x, y) {
		byId('knob').style.translate = `${x * TRAVEL * 100}cqw ${y * TRAVEL * 100}cqw`;
		byId('stick').classList.toggle('held', stick.finger !== null);
		const length = Math.min(Math.hypot(x, y), 1);
		// Starts at 0 behind the dead zone, and is finer around the middle
		const scale = length > DEAD_ZONE ? ((length - DEAD_ZONE) / (1 - DEAD_ZONE)) ** 1.5 / length : 0;
		game.steer(playing ? x * scale : 0, playing ? y * scale : 0);

		// An arrow needs a clear move, and then stays until the stick is almost back
		let arrow = null;
		if (!playing && length > (stick.arrow ? 0.35 : 0.55))
			arrow = Math.abs(x) > Math.abs(y) ? (x < 0 ? 'left' : 'right') : (y < 0 ? 'up' : 'down');
		if (arrow !== stick.arrow) {
			stick.arrow = arrow;
			update();
		}
	}

	function onKeyDown(event) {
		if (event.pointerType === 'mouse' && !document.body.classList.contains('touch'))
			return;
		event.preventDefault();
		if (event.target.closest('#stick')) {
			if (stick.finger === null) {
				stick.finger = event.pointerId;
				moveStick(event);
			}
			return;
		}
		fingers.set(event.pointerId, keyAt(event.clientX, event.clientY));
		// Without this, we'd only hear about the finger while it's on the key where it started.
		event.target.releasePointerCapture?.(event.pointerId);
		update();
	}

	function onMove(event) {
		if (event.pointerId === stick.finger) {
			event.preventDefault();
			moveStick(event);
		} else if (fingers.has(event.pointerId)) {
			event.preventDefault();
			fingers.set(event.pointerId, keyAt(event.clientX, event.clientY));
			update();
		}
	}

	function releaseStick() {
		stick.finger = null;
		setStick(0, 0);
	}

	function onUp(event) {
		if (event.pointerId === stick.finger)
			releaseStick();
		if (fingers.delete(event.pointerId))
			update();
	}

	function releaseAll() {
		fingers.clear();
		releaseStick();
		update();
	}

	// SDL makes mouse clicks out of touches. That's what the menus need, but in a mission they would fire.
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
