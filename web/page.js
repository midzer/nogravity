// The browser's side of the web version: loading, saving and canvas size.
// The game's C++ code calls the functions in Module.page, see src/lt_web.cpp.
// Part of No Gravity, web version, based on AstroMenace's web version.
// SPDX-License-Identifier: GPL-3.0-or-later

'use strict';

const $ = (id) => document.getElementById(id);
const canvas = $('canvas');
const body = document.body.classList;

const STORAGE_PREFIX = 'nogravity.';
// These are filled in by build.sh
const DATA_HASH = '@DATA_HASH@';
const DATA_SIZE = Number('@DATA_SIZE@');		// unpacked
const GAME_HASH = '@GAME_HASH@';

let running = false;


// ---------------------------------------------------------------- Messages

function showLoading(text) {
	$('progress').textContent = text;
	body.add('loading');
}

function hideLoading() {
	body.remove('loading');
	canvas.focus();
}

// Shows a message with a button. The game's picture stays visible behind it.
function showMessage(text, buttonText, onClick) {
	$('text').textContent = text;
	$('retry').textContent = buttonText;
	$('retry').onclick = () => {
		body.remove('message');
		onClick();
	};
	body.add('message');
}

function crash(text) {
	if (!running && body.contains('message'))
		return;					// keep the first message, it's the one that matters
	running = false;
	Touch.setLayout(0);
	suspendAudio();
	showMessage(text, 'Reload', () => location.reload());
}


// Goes away by itself
function showNotice(text) {
	$('notice').textContent = text;
	$('notice').hidden = false;
	setTimeout(() => $('notice').hidden = true, 8000);
}


// ---------------------------------------------------------------- Download

// Kept in the Cache API under its hash, because browsers don't like to keep files this large in their own cache.
async function fetchData(url) {
	let cache = null;
	try {
		cache = await caches.open(`${STORAGE_PREFIX}data`);
		const cached = await cache.match(url);
		if (cached)
			return cached;
		for (const old of await cache.keys())
			await cache.delete(old);
	} catch (error) {			// private windows, and pages without https
		console.warn("Can't use the cache:", error);
		cache = null;
	}

	const response = await fetch(url);
	if (!response.ok)
		throw new Error(`${response.status} ${response.statusText}`);
	cache?.put(url, response.clone()).catch((error) => console.warn("Couldn't cache the data:", error));
	return response;
}

async function forgetData() {
	try {
		await caches.delete(`${STORAGE_PREFIX}data`);
	} catch {}					// (there's no cache in private windows)
}

async function downloadData() {
	const response = await fetchData(`NOGRAVITY.RMX.gz?${DATA_HASH}`);
	const total = Number(response.headers.get('Content-Length'));
	const reader = response.body.getReader();
	let received = 0;
	const packed = new ReadableStream({
		async pull(controller) {
			const { done, value } = await reader.read();
			if (done) {
				controller.close();
				return;
			}
			received += value.length;
			showLoading(`Loading… ${total ? `${Math.min(100, Math.floor(100 * received / total))}%` : `${(received / 1e6).toFixed(0)} MB`}`);
			controller.enqueue(value);
		},
		cancel: (reason) => reader.cancel(reason),
	});

	// The web server may have it unpacked by the browser already.
	const [head, all] = packed.tee();
	const headReader = head.getReader();
	const { value: start } = await headReader.read();
	headReader.cancel();
	const isPacked = start && start[0] === 0x1f && start[1] === 0x8b;
	const unpacked = (isPacked ? all.pipeThrough(new DecompressionStream('gzip')) : all).getReader();

	const data = new Uint8Array(DATA_SIZE);
	let size = 0;
	for (;;) {
		const { done, value } = await unpacked.read();
		if (done)
			break;
		if (size + value.length > DATA_SIZE)
			throw new Error('unexpected size');
		data.set(value, size);
		size += value.length;
	}
	if (size !== DATA_SIZE)
		throw new Error('incomplete');
	return data;
}

async function downloadDataWithRetries() {
	for (;;) {
		try {
			showLoading('Loading…');
			return await downloadData();
		} catch (error) {
			console.warn(error);
			await forgetData();
			await new Promise((resolve) =>
				showMessage(`Couldn't download the game's data.\n${error.message}`, 'Retry', resolve));
		}
	}
}


// ---------------------------------------------------------------- Saved files

let storageWarning = false;

function readStorage(key) {
	try {
		return localStorage.getItem(STORAGE_PREFIX + key);
	} catch (error) {
		console.warn(`Couldn't load ${key}:`, error);
		return null;
	}
}

// For the messages at the end
function savedText() {
	return storageWarning ? '' : '\nYour progress is saved.';
}

function writeStorage(key, text) {
	try {
		localStorage.setItem(STORAGE_PREFIX + key, text);
	} catch (error) {
		if (!storageWarning)
			showNotice("Your browser doesn't let the game save anything. Your progress will be lost when you leave.");
		storageWarning = true;
		console.warn(`Couldn't save ${key}:`, error);
	}
}


// ---------------------------------------------------------------- Audio

// The game's audio context isn't reachable from outside, so remember it when it's made.
const audioContexts = [];
for (const name of ['AudioContext', 'webkitAudioContext']) {
	const Original = window[name];
	if (Original)
		window[name] = class extends Original {
			constructor(...args) {
				super(...args);
				audioContexts.push(this);
			}
		};
}

function allAudioContexts() {
	return audioContexts.filter((context) => context.state !== 'closed');
}

function suspendAudio() {
	allAudioContexts().forEach((context) => context.suspend());
}

function resumeAudio() {
	allAudioContexts().forEach((context) => context.resume());
}


// ---------------------------------------------------------------- Canvas

let idleTimer = 0;
function onMouseMove() {
	body.remove('idle');
	clearTimeout(idleTimer);
	idleTimer = setTimeout(() => body.add('idle'), 2500);
}
window.addEventListener('mousemove', onMouseMove);
onMouseMove();

canvas.addEventListener('webglcontextlost', (event) => {
	event.preventDefault();
	crash(`The browser has reset the graphics. Please reload the page.${savedText()}`);
});


// ---------------------------------------------------------------- Text input

// Only for touch screens, see WebAskText().
function askText(current, maxLength) {
	$('nametext').maxLength = maxLength;
	$('nametext').value = current;
	body.add('name');
	$('nametext').focus();
}

$('name').addEventListener('submit', (event) => {
	event.preventDefault();
	body.remove('name');
	$('nametext').blur();
	window.scrollTo(0, 0);			// the phone's keyboard may have moved the page
	const text = Module.stringToNewUTF8($('nametext').value.trim());
	Module._Web_SetText(text);
	Module._free(text);
	canvas.focus();
});
// Keep the game from getting (and blocking) these keys.
for (const type of ['keydown', 'keyup', 'keypress'])
	$('name').addEventListener(type, (event) => event.stopPropagation());


// ---------------------------------------------------------------- Start

function onVisibilityChange() {
	if (!running)
		return;
	if (document.hidden) {
		Module._Web_PageHidden();		// pauses the mission
		suspendAudio();
	} else {
		resumeAudio();
	}
}
document.addEventListener('visibilitychange', onVisibilityChange);

// iOS suspends audio after a phone call or when Siri comes up, and wants a touch to resume it.
window.addEventListener('pointerdown', () => {
	if (running && !document.hidden)
		resumeAudio();
});

async function start() {
	body.remove('start');
	body.add('loading');

	if (typeof DecompressionStream === 'undefined' || typeof WebAssembly === 'undefined'
			|| !document.createElement('canvas').getContext('webgl')) {
		crash('This browser is too old to run the game: it needs WebGL.');
		return;
	}

	let data = await downloadDataWithRetries();
	showLoading('Starting…');

	window.Module = {
		canvas,
		arguments: new URLSearchParams(location.search).getAll('arg'),
		locateFile: (file) => `${file}?${GAME_HASH}`,
		print: (text) => console.log(text),
		printErr: (text) => console.warn(text),
		onAbort: (reason) => crash(`The game has crashed.\n${reason}`),
		preRun: [() => {
			Module.FS_createDataFile('/', 'NOGRAVITY.RMX', data, true, false, true);
			data = null;
		}],
		page: {
			setLayout: (layout) => {
				if (!running) {
					running = true;
					hideLoading();
					Module._Web_SetTouch(body.contains('touch') ? 1 : 0);
				}
				Touch.setLayout(layout);
			},
			gameEnded: () => crash(`Thanks for playing!${savedText()}`),
			readStorage,
			writeStorage,
			askText,
		},
	};

	window.addEventListener('error', (event) => crash(`The game has crashed.\n${event.message}`));
	window.addEventListener('unhandledrejection', (event) => running || crash(`The game couldn't start.\n${event.reason}`));

	const script = document.createElement('script');
	script.src = `nogravity.js?${GAME_HASH}`;
	script.onerror = () => crash("Couldn't download the game.");
	script.onload = () => {
		Touch.init({
			buttons: (bits) => running && Module._Web_Touch(bits),
			steer: (x, y) => running && Module._Web_Steer(x, y),
			device: (touch) => running && Module._Web_SetTouch(touch),
		});
	};
	document.body.append(script);
}

$('play').onclick = start;
$('play').focus();
