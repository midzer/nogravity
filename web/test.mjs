#!/usr/bin/env node
// Tests of the web version, needs Node 22+ and a Chromium based browser (thorium-browser, or $BROWSER).
// Part of No Gravity, web version. Based on AstroMenace's web version.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// usage: web/test.mjs [scenario...]		(all scenarios by default, they run at the same time)
//
// Screenshots go to build-web/test. Any console error, exception or WebGL error is a failure.

import { spawn } from 'node:child_process';
import { createServer } from 'node:http';
import { createReadStream, existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { dirname, extname, join, normalize } from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = join(dirname(fileURLToPath(import.meta.url)), '..');
const DIST = process.env.DIST || join(ROOT, 'build-web/dist');
const OUT = join(ROOT, 'build-web/test');
const PROFILES = join(ROOT, 'build-web/profiles');
const BROWSER = process.env.BROWSER || 'thorium-browser';
const TYPES = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.png': 'image/png',
	'.txt': 'text/plain', '.md': 'text/plain' };

export const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

export function serve({ failData = 0 } = {}) {
	const state = { requests: [], failData };
	const server = createServer((request, response) => {
		const path = normalize(decodeURIComponent(new URL(request.url, 'http://x').pathname));
		const file = join(DIST, path === '/' ? 'index.html' : path);
		state.requests.push(path);
		if (path === '/NOGRAVITY.RMX.gz' && state.failData-- > 0) {
			response.writeHead(503).end();
			return;
		}
		if (!file.startsWith(DIST) || !existsSync(file)) {
			response.writeHead(404).end();
			return;
		}
		response.writeHead(200, { 'Content-Type': TYPES[extname(file)] || 'application/octet-stream',
			'Content-Length': statSync(file).size });
		createReadStream(file).pipe(response);
	});
	return new Promise((resolve) => server.listen(0, '127.0.0.1', () =>
		resolve({ ...state, state, url: `http://127.0.0.1:${server.address().port}/`, close: () => server.close() })));
}

export class Page {
	static all = new Set();
	static async open(name, url, { mobile = null, init = '', flags = [] } = {}) {
		const page = new Page();
		page.name = name;
		page.server = url;
		Page.all.add(page);
		page.errors = [];
		page.log = [];
		page.handlers = new Map();
		mkdirSync(PROFILES, { recursive: true });		// not in /tmp, which can be too small for the browser's cache
		page.profile = mkdtempSync(join(PROFILES, 'profile-'));
		page.process = spawn(BROWSER, ['--headless=new', '--ignore-gpu-blocklist', '--enable-gpu',
			'--mute-audio', '--no-first-run', '--autoplay-policy=no-user-gesture-required',
			'--remote-debugging-port=0', `--user-data-dir=${page.profile}`,
			`--window-size=1280,820`, ...flags, 'about:blank'], { stdio: 'ignore' });
		page.exited = new Promise((resolve) => page.process.once('exit', resolve));

		const portFile = join(page.profile, 'DevToolsActivePort');
		for (let i = 0; !existsSync(portFile) || !readFileSync(portFile, 'utf8').includes('\n'); i++) {
			if (i > 150)
				throw new Error("the browser didn't start");
			await sleep(100);
		}
		const port = readFileSync(portFile, 'utf8').split('\n')[0];
		const targets = await (await fetch(`http://127.0.0.1:${port}/json`)).json();
		page.socket = new WebSocket(targets.find((target) => target.type === 'page').webSocketDebuggerUrl);
		await new Promise((resolve, reject) => {
			page.socket.onopen = resolve;
			page.socket.onerror = reject;
		});
		page.pending = new Map();
		page.id = 0;
		page.socket.onmessage = ({ data }) => page.onMessage(JSON.parse(data));

		await Promise.all(['Page', 'Runtime', 'Log', 'Network'].map((domain) => page.send(`${domain}.enable`)));
		if (mobile) {
			await page.send('Emulation.setDeviceMetricsOverride', { ...mobile, deviceScaleFactor: 2, mobile: true,
				screenWidth: mobile.width, screenHeight: mobile.height });
			await page.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
		} else {
			await page.send('Emulation.setDeviceMetricsOverride', { width: 1280, height: 720, deviceScaleFactor: 1, mobile: false });
		}
		if (init)
			await page.send('Page.addScriptToEvaluateOnNewDocument', { source: init });
		await page.goto(url);
		return page;
	}

	onMessage(message) {
		if (message.id) {
			const { resolve, reject } = this.pending.get(message.id);
			this.pending.delete(message.id);
			message.error ? reject(new Error(message.error.message)) : resolve(message.result);
			return;
		}
		const { method, params } = message;
		if (method === 'Runtime.consoleAPICalled') {
			const text = params.args.map((arg) => arg.value ?? arg.description ?? '').join(' ');
			this.log.push(text);
			if (params.type === 'error' || /glError|not supported:|INVALID_|GL error|InfoLog[^]*(error|warning)/i.test(text))
				this.errors.push(text);
		} else if (method === 'Runtime.exceptionThrown') {
			const details = params.exceptionDetails;
			this.errors.push(details.exception?.description || details.text);
		} else if (method === 'Log.entryAdded' && (params.entry.level === 'error' || /WebGL|GL_/.test(params.entry.text))) {
			this.errors.push(`${params.entry.text} ${params.entry.url || ''}`);
		}
		this.handlers.get(method)?.(params);
	}

	send(method, params = {}) {
		return new Promise((resolve, reject) => {
			this.pending.set(++this.id, { resolve, reject });
			this.socket.send(JSON.stringify({ id: this.id, method, params }));
		});
	}

	async eval(expression) {
		const { result, exceptionDetails } = await this.send('Runtime.evaluate',
			{ expression, awaitPromise: true, returnByValue: true, userGesture: true });
		if (exceptionDetails)
			throw new Error(exceptionDetails.exception?.description || exceptionDetails.text);
		return result.value;
	}

	async goto(url) {
		const loaded = new Promise((resolve) => this.handlers.set('Page.loadEventFired', resolve));
		await this.send('Page.navigate', { url });
		await loaded;
	}

	async until(what, expression, seconds = 60) {
		for (const end = Date.now() + seconds * 1000; Date.now() < end; await sleep(100))
			if (await this.eval(expression))
				return;
		await this.screenshot('timeout');
		throw new Error(`timeout: ${what}`);
	}

	async untilLog(pattern, seconds = 60) {
		for (const end = Date.now() + seconds * 1000; Date.now() < end; await sleep(100))
			if (this.log.some((line) => pattern.test(line)))
				return;
		await this.screenshot('timeout');
		throw new Error(`timeout: ${pattern}`);
	}

	async screenshot(name) {
		const { data } = await this.send('Page.captureScreenshot', { format: 'png' });
		mkdirSync(OUT, { recursive: true });
		const file = join(OUT, `${this.name}-${name}.png`);
		writeFileSync(file, Buffer.from(data, 'base64'));
		return file;
	}

	// Position in the page of a point in the game's 640x480 coordinates.
	async point(x, y) {
		const rect = await this.eval(`(() => { const r = document.getElementById('canvas').getBoundingClientRect();
			return [r.x, r.y, r.width, r.height]; })()`);
		return { x: rect[0] + x / 640 * rect[2], y: rect[1] + y / 480 * rect[3] };
	}

	async click(x, y) {
		const at = await this.point(x, y);
		await this.send('Input.dispatchMouseEvent', { type: 'mouseMoved', ...at });
		await sleep(120);
		await this.send('Input.dispatchMouseEvent', { type: 'mousePressed', button: 'left', clickCount: 1, ...at });
		await sleep(80);
		await this.send('Input.dispatchMouseEvent', { type: 'mouseReleased', button: 'left', clickCount: 1, ...at });
		await sleep(120);
	}

	touch(type, ...touchPoints) {
		return this.send('Input.dispatchTouchEvent', { type, touchPoints });
	}

	async tapAt(at) {
		await this.touch('touchStart', at);
		await sleep(60);
		await this.touch('touchEnd');
		await sleep(150);
	}

	async tap(x, y) {
		await this.tapAt(await this.point(x, y));
	}

	center(id) {
		return this.eval(`(() => { const r = document.getElementById('${id}').getBoundingClientRect();
			return { x: r.x + r.width / 2, y: r.y + r.height / 2 }; })()`);
	}

	async key(key, code, vk, ms = 80) {
		const params = { key, code, windowsVirtualKeyCode: vk, nativeVirtualKeyCode: vk };
		await this.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', ...params });
		await sleep(ms);
		await this.send('Input.dispatchKeyEvent', { type: 'keyUp', ...params });
		await sleep(80);
	}

	async play() {
		await this.eval(`document.body.classList.contains('start') || document.body.classList.contains('message') ? document.getElementById('play').click() : 0`);
		await this.until('game start', `document.body.className.includes('start') === false && !document.body.classList.contains('loading') || document.body.classList.contains('message')`);
		if (await this.eval(`document.body.classList.contains('message')`))
			throw new Error(await this.eval(`document.getElementById('text').textContent`));
	}

	async type(text) {
		for (const key of text) {
			const params = { key, code: `Key${key.toUpperCase()}`, windowsVirtualKeyCode: key.toUpperCase().charCodeAt(0) };
			await this.send('Input.dispatchKeyEvent', { type: 'keyDown', text: key, ...params });
			await sleep(50);
			await this.send('Input.dispatchKeyEvent', { type: 'keyUp', ...params });
			await sleep(50);
		}
	}

	// From the start button to the main menu, skipping the first picture of the intro.
	async toMenu(skip = () => this.key('Escape', 'Escape', 27)) {
		this.menus = 0;
		await this.play();
		await sleep(1500);
		await skip();						// the second one goes away by itself
		await this.menu(MAIN, 'menu');
	}

	// Wait for the next menu, which must have this many entries, and make a screenshot of it.
	async menu(entries, name) {
		for (let i = 0;; i++) {
			const menu = await this.eval('Module._Web_Menu()');
			if (menu && Math.floor(menu / 100) > this.menus) {
				if (menu % 100 !== entries)
					break;
				this.menus = Math.floor(menu / 100);
				await sleep(150);				// so that it doesn't take the next key for a repeated one
				if (name)
					await this.screenshot(name);
				return;
			}
			if (i > 150)
				break;
			await sleep(100);
		}
		await this.screenshot('unexpected');
		const now = await this.eval('Module._Web_Menu()');
		throw new Error(`the ${name || 'next'} menu did not open: ${now} after ${this.menus}`);
	}

	async close() {
		Page.all.delete(this);
		await this.send('Browser.close').catch(() => {});
		await Promise.race([this.exited, sleep(5000)]);
		this.process.kill();
		rmSync(this.profile, { recursive: true, force: true, maxRetries: 5, retryDelay: 200 });
	}
}


// ---------------------------------------------------------------- Scenarios

// Entries of the menus
const MAIN = 7, OPTIONS = 8, VIDEO = 5, QUIT = 2, PILOTS = 3, TEXT = 3, EPISODES = 7, MAP = 11, PAUSE = 5;

function check(what, condition) {
	if (!condition)
		throw new Error(`failed: ${what}`);
}

const PHONE = { width: 844, height: 390 };
const PHONE_PORTRAIT = { width: 390, height: 844 };

const enter = (page) => page.key('Enter', 'Enter', 13);
const escape = (page) => page.key('Escape', 'Escape', 27);
const down = async (page, times = 1) => {
	for (let i = 0; i < times; i++)
		await page.key('ArrowDown', 'ArrowDown', 40);
};
const has = (page, name) => page.eval(`document.body.classList.contains('${name}')`);
const saved = (page, extension) => page.eval(`atob(localStorage.getItem('nogravity.${extension}') || '')`);
const inMission = (page) => page.until('mission', `document.body.classList.contains('game')`, 30);

// From the main menu to the list of pilots, with a new one.
async function newPilot(page, name) {
	await enter(page);					// Play a game
	await page.menu(PILOTS, 'nopilots');
	await enter(page);					// Add pilot
	await page.menu(TEXT);
	for (let i = 0; i < 6; i++)
		await page.key('Backspace', 'Backspace', 8);
	await page.type(name);
	await page.screenshot('name');
	await enter(page);
	await page.menu(PILOTS + 1, 'pilots');
}

// From the list of pilots into the first mission of the training.
async function toMission(page) {
	await enter(page);
	await page.menu(EPISODES);
	await enter(page);
	await page.menu(MAP, 'map');
	await enter(page);
	await sleep(1500);
	await page.screenshot('briefing');
	await enter(page);
	await inMission(page);
	await sleep(1500);
}

const SCENARIOS = {
	// Look around in the menus, then quit.
	async menus(server) {
		const page = await Page.open('menus', server.url);
		const text = await page.eval(`document.getElementById('start').innerText`);
		for (const part of ['Click here to load', 'MB download', 'Escape', 'realtech VR', 'GPL-2.0-or-later'])
			check(`start screen says "${part}"`, text.includes(part));
		for (const link of await page.eval(`[...document.querySelectorAll('#start a')].map((a) => a.getAttribute('href')).filter((a) => !a.startsWith('http'))`))
			check(`link ${link}`, (await fetch(server.url + link)).ok);
		await page.screenshot('start');
		await page.toMenu();
		const context = await page.eval(`document.getElementById('canvas').getContext('webgl')?.constructor.name`);
		check(`WebGL 1 is used, not ${context}`, context === 'WebGLRenderingContext');

		await down(page);
		await enter(page);
		await page.menu(OPTIONS, 'options');
		await down(page, 1);
		await enter(page);
		await page.menu(VIDEO, 'video');
		await escape(page);
		await page.menu(OPTIONS);
		await escape(page);
		await page.menu(MAIN);
		await page.click(320, 264);				// Instructions
		await sleep(1000);
		await page.screenshot('help');
		await escape(page);
		await page.menu(MAIN);
		await escape(page);
		await page.menu(QUIT, 'quit');
		await enter(page);
		await page.until('end screen', `document.body.classList.contains('message')`, 10);
		check('end screen text', (await page.eval(`document.getElementById('text').textContent`)).startsWith('Thanks for playing!'));
		return page;
	},

	async mission(server) {
		const page = await Page.open('mission', server.url);
		await page.toMenu();
		await newPilot(page, 'ada');
		await toMission(page);
		await page.screenshot('start');
		const at = await page.point(500, 300);
		await page.send('Input.dispatchMouseEvent', { type: 'mouseMoved', ...at });
		await page.send('Input.dispatchMouseEvent', { type: 'mousePressed', button: 'left', clickCount: 1, ...at });
		await sleep(700);
		await page.screenshot('fire');
		await page.send('Input.dispatchMouseEvent', { type: 'mouseReleased', button: 'left', clickCount: 1, ...at });

		await escape(page);
		await page.menu(PAUSE, 'pause');
		await escape(page);						// Continue
		await inMission(page);
		await escape(page);
		await page.menu(PAUSE);
		await down(page, 1);					// See briefing
		await enter(page);
		await sleep(600);
		await page.screenshot('seebriefing');
		await enter(page);
		await inMission(page);
		await escape(page);
		await page.menu(PAUSE);
		await down(page, 2);					// Repeat mission
		await enter(page);
		await sleep(500);
		await inMission(page);
		await sleep(800);
		await page.screenshot('again');
		await escape(page);
		await page.menu(PAUSE);
		await down(page, 3);					// Main menu
		await enter(page);
		await page.menu(MAIN, 'aborted');
		return page;
	},

	// Settings and pilots survive a reload. A hidden page pauses the mission.
	async saves(server) {
		const page = await Page.open('saves', server.url);
		await page.toMenu();
		await down(page);
		await enter(page);
		await page.menu(OPTIONS);
		await enter(page);						// English -> French
		await page.menu(OPTIONS, 'french');
		await escape(page);
		await page.menu(MAIN);
		const ini = await saved(page, 'ini');
		check(`language is saved in ${ini.slice(0, 300)}`, /Language\s*=\s*1/i.test(ini));
		await newPilot(page, 'grace');
		check('pilot is saved', (await saved(page, 'pts')).includes('grace'));

		await page.goto(server.url);
		await page.toMenu();
		await enter(page);
		await page.menu(PILOTS + 1, 'reloaded');
		check('data comes from the cache', server.requests.filter((path) => path.endsWith('.gz')).length === 1);
		await toMission(page);
		await page.eval(`Object.defineProperty(document, 'hidden', { get: () => window.isHidden });
			window.isHidden = true; document.dispatchEvent(new Event('visibilitychange'));
			window.isHidden = false; document.dispatchEvent(new Event('visibilitychange'))`);
		await page.menu(PAUSE, 'hidden');
		return page;
	},

	// No storage at all, and a download that fails twice.
	async trouble(server) {
		server.state.failData = 2;
		const page = await Page.open('trouble', server.url, { init: `
			Storage.prototype.getItem = Storage.prototype.setItem = () => { throw new Error('blocked'); };` });
		for (let i = 0; i < 2; i++) {
			await page.eval(`document.getElementById('${i ? 'retry' : 'play'}').click()`);
			await sleep(200);
			await page.until('message', `document.body.classList.contains('message')`, 10);
		}
		await page.screenshot('download');
		page.errors = [];						// the browser has reported the failed downloads
		await page.eval(`document.getElementById('play').onclick = null;
			document.getElementById('play').id = 'oldplay'; document.getElementById('retry').id = 'play'`);
		await page.toMenu();
		await newPilot(page, 'joan');
		check('there is a notice', await page.eval(`document.getElementById('notice').textContent.includes('save')`));
		return page;
	},

	phone: (server) => phone(server, 'phone', PHONE),
	portrait: (server) => phone(server, 'portrait', PHONE_PORTRAIT),
};

async function phone(server, name, mobile) {
	const page = await Page.open(name, server.url, { mobile });
	const press = async (id, ms = 100) => {
		await page.touch('touchStart', await page.center(id));
		await sleep(ms);
		await page.touch('touchEnd');
		await sleep(200);
	};
	// Put a finger on the stick and move it, from -1 to 1
	const stickAt = async (x, y) => {
		const { x: left, y: top, size } = await page.eval(`(() => { const r = document.getElementById('stick').getBoundingClientRect();
			return { x: r.x + r.width / 2, y: r.y + r.height / 2, size: r.width }; })()`);
		return { x: left + x * size * 0.34, y: top + y * size * 0.34 };
	};
	const tilt = async (x, y, ms = 100) => {
		await page.touch('touchStart', await stickAt(0, 0));
		await page.touch('touchMove', await stickAt(x, y));
		await sleep(ms);
		await page.touch('touchEnd');
		await sleep(200);
	};
	await page.screenshot('start');
	check('touch help', (await page.eval(`document.getElementById('start').innerText`)).includes('stick on the left'));
	await page.tapAt(await page.center('play'));
	await page.toMenu(() => press('fire'));

	await page.tap(320, 209);				// Play a game, by tapping on it
	await page.menu(PILOTS, 'nopilots');
	await press('fire');					// Add pilot
	await page.until('text field', `document.body.classList.contains('name')`, 5);
	await page.menu(TEXT);
	await page.eval(`document.getElementById('nametext').select()`);
	await page.send('Input.insertText', { text: 'Hedy' });
	await page.screenshot('name');
	await page.eval(`document.querySelector('#name button').click()`);
	await page.menu(PILOTS + 1, 'pilots');
	check('pilot is saved', (await saved(page, 'pts')).includes('Hedy'));
	await tilt(0, 1);
	await tilt(0, -1);
	await press('fire');					// the pilot
	await page.menu(EPISODES);
	await press('fire');					// Training
	await page.menu(MAP);
	await tilt(0, -1);						// another ship
	await page.screenshot('map');
	await press('fire');
	await sleep(1500);
	await press('fire');
	await inMission(page);
	await sleep(1500);
	check('touch keys are shown', await page.eval(`getComputedStyle(document.getElementById('thrust')).display !== 'none'`));
	await page.screenshot('mission');

	const held = () => page.eval(`[...document.querySelectorAll('.held')].map((key) => key.id).sort().join()`);
	// What the page tells the game
	await page.eval(`{ const steer = Module._Web_Steer; Module._Web_Steer = (x, y) => { window.steered = [x, y]; steer(x, y); }; }`);
	const moved = () => sleep(100);			// the browser delivers moves with the next frame
	const steered = async () => (await page.eval('window.steered')).map((value) => Math.round(value * 100) / 100).join();
	const [middle, half, full, outside, fire] = await Promise.all([stickAt(0, 0), stickAt(-0.5, 0), stickAt(-1, 0),
		stickAt(-0.9, -3), page.center('fire')]);
	await page.touch('touchStart', { ...middle, id: 1 });
	check('nothing in the middle', (await steered()) === '0,0');
	await page.touch('touchMove', { ...half, id: 1 });
	await moved();
	const slow = Number((await steered()).split(',')[0]);
	check(`half way is slow: ${slow}`, slow < -0.2 && slow > -0.4);
	await sleep(700);
	await page.screenshot('slow');
	await page.touch('touchMove', { ...full, id: 1 });
	await moved();
	const [fast, level] = (await steered()).split(',').map(Number);
	check(`all the way is full speed: ${fast}, ${level}`, fast < -0.95 && Math.abs(level) < 0.05);
	await page.touch('touchStart', { ...full, id: 1 }, { ...fire, id: 2 });
	await sleep(700);
	check('two fingers', (await held()) === 'fire,stick');
	await page.screenshot('stick');
	await page.touch('touchMove', { ...outside, id: 1 }, { ...fire, id: 2 });
	await moved();
	const [x, y] = await page.eval('window.steered');
	check(`the finger can leave the stick: ${x}, ${y}`, y < -0.9 && Math.abs(Math.hypot(x, y) - 1) < 0.01);
	await page.touch('touchEnd');
	await sleep(100);
	check('all is released', (await held()) === '' && (await steered()) === '0,0');

	// Fingers on the picture do nothing
	await page.eval('window.steered = null');
	const from = await page.point(250, 200);
	await page.touch('touchStart', from);
	for (let i = 1; i <= 12; i++) {
		await page.touch('touchMove', { x: from.x + i * 10, y: from.y });
		await sleep(30);
	}
	await page.touch('touchEnd');
	check('dragging over the picture does not steer', await page.eval('window.steered === null'));
	for (const id of ['weapon', 'turbo', 'lock', 'thrust', 'nav'])
		await press(id);
	await sleep(300);
	await page.screenshot('buttons');

	await press('pause');
	await page.menu(PAUSE, 'paused');
	await press('weapon');					// Back
	await inMission(page);
	await press('pause');
	await page.menu(PAUSE);
	await page.tap(320, 245);				// Repeat mission
	await page.screenshot('tapped');
	await press('fire');
	await sleep(500);
	await inMission(page);
	await sleep(800);
	check('tapping in the pause menu works', await page.eval('!Module._Web_Menu()'));
	await page.screenshot('repeated');
	return page;
}

async function run(name) {
	const server = await serve();
	let page;
	const started = Date.now();
	try {
		page = await SCENARIOS[name](server);
		check(`no errors in the console, but got:\n${[...new Set(page.errors)].slice(0, 5).join('\n')}`, !page.errors.length);
		console.log(`ok      ${name} (${((Date.now() - started) / 1000).toFixed(0)} s)`);
		return true;
	} catch (error) {
		console.log(`FAILED  ${name}: ${error.message}`);
		for (const other of Page.all)
			if (other.server === server.url && other.errors.length)
				console.log([...new Set(other.errors)].slice(0, 5).join('\n'));
		return false;
	} finally {
		await Promise.all([...Page.all].filter((other) => other.server === server.url).map((other) => other.close()));
		server.close();
	}
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
	const names = process.argv.length > 2 ? process.argv.slice(2) : Object.keys(SCENARIOS);
	const results = await Promise.all(names.map(run));
	process.exit(results.every(Boolean) ? 0 : 1);
}
