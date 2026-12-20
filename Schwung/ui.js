import { isCapacitiveTouchMessage, decodeDelta, decodeAcceleratedDelta } from '/data/UserData/schwung/shared/input_filter.mjs';
import { drawMenuHeader, drawMenuList, drawMenuFooter, menuLayoutDefaults } from '/data/UserData/schwung/shared/menu_layout.mjs';
import { announce } from '/data/UserData/schwung/shared/screen_reader.mjs';

const jog = 14, click = 3, shiftButton = 49, menu = 50, firstKnob = 71;
const banks = ['Factory', 'General MIDI', 'GM kits'];
const gmMode = { key: 'gmMode', label: 'General MIDI', help: 'Turns on sixteen MIDI parts. Bank zero is General MIDI. Bank eight thousand one hundred ninety two selects Factory sounds.' };
const padFields = [
    ['Sound', 'Sets which percussion sound this MIDI note plays. Off makes the note silent.'],
    ['Tuning', 'Transposes the sound in semitones.'], ['Decay', 'Changes the length of this hit.'],
    ['Colour', 'Changes the spectrum or pitch sweep of the sound.'], ['Level', 'Sets the level of this hit.'],
    ['Pan', 'Moves this hit left or right.'], ['Choke group', 'A hit stops other ringing hits in the same nonzero group.']
];

let pages = [], page = 0, gmFamilies = [], padNames = [];
let pageCache = new Map(), bankCache = new Map(), stack = [];
let preset = 0, presetBank = 0, presetNumber = 0, presetName = '';
let editing = false, shifted = false, redraw = true, overlay = null;
let updates = [], pending = null, clock = 0;

const read = key => String(host_module_get_param(key) ?? '');
const set = (key, value) => host_module_set_param(key, String(value));
const valueOf = key => read(`t:${key}`).trim();
const say = text => { if (text) announce(text); };
const trim = (text, max = 20) => String(text).slice(0, max);
const modulo = (number, count) => ((number % count) + count) % count;
const currentMenu = () => stack[stack.length - 1];
const submenu = (label, open) => ({ label, open });
const action = (label, run, help) => ({ label, run, help });

function json(key) {
    try { return JSON.parse(read(key)) || []; } catch (_) { return []; }
}

function pageControls(index) {
    if (!pageCache.has(index)) {
        const controls = json(`page:${index}`).map(([key, label, help]) => ({ key, label, help }));
        if (controls.length) pageCache.set(index, controls);
    }
    return pageCache.get(index) || [];
}

function entries(bank, group) {
    const key = `${bank}:${group}`;
    if (!bankCache.has(key)) {
        const programs = json(`bank:${key}`);
        if (programs.length) bankCache.set(key, programs);
    }
    return bankCache.get(key) || [];
}

function refreshPreset() {
    const current = Number(read('preset'));
    if (current === preset && presetName) return;
    preset = current;
    presetBank = current < 32 || current >= 168 ? 0 : current < 160 ? 1 : 2;
    if (!updates.some(request => request.preset)) {
        presetNumber = presetBank === 0 ? (current < 32 ? current : current - 136)
            : current - (presetBank === 1 ? 32 : 160);
    }
    presetName = read('preset_name');
    redraw = true;
}

function showValue(control) {
    const value = valueOf(control.key);
    overlay = { label: control.label, value, until: clock + 45 };
    say(`${control.label}, ${value}`);
    redraw = true;
}

function queueWrite(request) {
    const last = updates[updates.length - 1];
    if (request.preset && last && last.preset) {
        last.value = request.value;
    } else if (request.delta && last && last.key === request.key && last.control) {
        last.delta = Math.max(-64, Math.min(64, last.delta + request.delta));
    } else if (updates.length < 16) {
        updates.push(request);
    }
    redraw = true;
}

function edit(control, delta) {
    if (control && delta) queueWrite({ key: `${shifted ? 'fine' : 'step'}:${control.key}`, delta, control });
}

function select(index) {
    queueWrite({ key: 'preset', value: index, preset: true });
}

function serviceEdits() {
    if (pending) {
        if (pending.preset) {
            if (Number(read('preset')) !== pending.value && clock < pending.until) return;
            refreshPreset();
            if (!updates.some(request => request.preset)) {
                say(preset === pending.value ? `${banks[presetBank]}, ${presetName}` : 'Preset selection did not complete');
            }
        } else if (pending.control) {
            if (read(pending.control.key) === pending.before && clock < pending.until) return;
            if (!updates.length) showValue(pending.control);
        } else if (pending.spoken) {
            say(pending.spoken);
        }
        pending = null;
        redraw = true;
    }
    if (!updates.length) return;
    const request = updates.shift();
    if (request.delta === 0) return;
    if (request.control) request.before = read(request.control.key);
    set(request.key, request.delta ?? request.value);
    request.until = clock + 8;
    pending = request;
}

function speakRow(item) {
    if (!item) return;
    if (item.open) say(`${item.label}, submenu`);
    else if (item.key) say(`${item.label}, ${valueOf(item.key)}`);
    else say(item.value ? `${item.label}, ${item.value}` : item.label);
}

function open(title, items) {
    if (!items.length) return;
    const entry = { title, items, cursor: 0 };
    stack.push(entry);
    editing = false;
    overlay = null;
    redraw = true;
    say(title);
    speakRow(items[0]);
}

function up() {
    if (editing) {
        editing = false;
        speakRow(currentMenu().items[currentMenu().cursor]);
    } else if (stack.length) {
        stack.pop();
        const view = currentMenu();
        if (view) speakRow(view.items[view.cursor]);
        else say(`${presetName}, ${pages[page] || 'Performance'}`);
    }
    redraw = true;
}

function browse() {
    open('Browse presets', banks.map((name, bank) => submenu(name, () => {
        const programs = group => open(name, entries(bank, group).map(([index, title]) => action(title, () => select(index))));
        if (bank === 2) programs(0);
        else open(name, Array.from({ length: 16 }, (_, group) => submenu(
            bank === 1 && gmFamilies[group] ? gmFamilies[group] : `Programs ${group * 8 + 1} to ${group * 8 + 8}`, () => programs(group))));
    })));
}

function controls() {
    open('Control pages', pages.map((name, index) => submenu(name, () => {
        page = index;
        open(name, pageControls(index));
    })));
}

function parts() {
    const items = Array.from({ length: 16 }, (_, channel) => ({
        key: `part:${channel}`, label: `Channel ${channel + 1}`,
        help: 'Jog through General MIDI and Factory programs. Changes are heard in General MIDI mode.'
    }));
    open('MIDI parts', [gmMode, ...items]);
}

function pads() {
    const noteLabel = note => `${note}${padNames[note - 35] ? ` ${padNames[note - 35]}` : ''}`;
    open('Drum pads', Array.from({ length: 8 }, (_, group) => submenu(`Notes ${group * 16} to ${group * 16 + 15}`, () => {
        open('Choose MIDI note', Array.from({ length: 16 }, (_, offset) => {
            const note = group * 16 + offset;
            return submenu(noteLabel(note), () => open(noteLabel(note), padFields.map(([label, help], field) => ({
                key: `pad:${note}:${field}`, label, help
            }))));
        }));
    })));
}

function mainMenu() {
    const items = [submenu('Browse presets', browse), submenu('Control pages', controls),
        submenu('MIDI parts', parts), submenu('Drum pads', pads),
        action('All sound off', () => queueWrite({ key: 'panic', value: 1, spoken: 'All sound off' })),
        action('Help', () => say('Jog chooses a preset. Shift and jog selects a knob page. Touch a knob to hear its value. Click a menu control to edit, or hold Shift and click for its help. Menu goes back one level.'))];
    if (typeof shadow_component_trailing_menus === 'function' && typeof shadow_component_run_action === 'function') {
        items.push(submenu('My Presets', () => {
            const nativePage = shadow_component_trailing_menus().find(entry => entry.name === 'My Presets');
            if (!nativePage) { say('My Presets is unavailable in this slot'); return; }
            open(nativePage.name, nativePage.entries.map(entry => ({
                label: entry.label, value: entry.value, run: () => shadow_component_run_action(entry.action)
            })));
        }));
    }
    open('Harmonic Thread', items);
}

function knobControl(index) { return pageControls(page)[index]; }

function draw() {
    clear_screen();
    const view = currentMenu();
    if (view) {
        drawMenuHeader(trim(view.title), editing ? 'EDIT' : '');
        drawMenuList({ items: view.items, selectedIndex: view.cursor,
            listArea: { topY: menuLayoutDefaults.listTopY, bottomY: menuLayoutDefaults.listBottomWithFooter },
            getLabel: item => item.label, getValue: item => item.key ? valueOf(item.key) : item.open ? '>' : item.value || '',
            valueAlignRight: true, prioritizeSelectedValue: true, announce: false });
        drawMenuFooter(editing ? 'Jog:edit Menu:done' : 'Click:open Menu:up');
    } else {
        drawMenuHeader('Harmonic Thread');
        print(2, 15, trim(presetName), 1);
        print(2, 28, trim(banks[presetBank]), 1);
        print(2, 41, trim(pages[page] || ''), 1);
        drawMenuFooter('Jog:preset Click:menu');
    }
    if (overlay) {
        fill_rect(2, 15, 124, 34, 0);
        print(4, 20, trim(overlay.label), 1);
        print(4, 34, trim(overlay.value), 1);
    }
    if (typeof host_flush_display === 'function') host_flush_display();
}

function init() {
    pages = json('page_names');
    gmFamilies = json('gm_families');
    padNames = json('pad_names');
    page = 0;
    presetName = '';
    stack = [];
    updates = [];
    pending = null;
    overlay = null;
    editing = shifted = false;
    pageCache = new Map();
    bankCache = new Map();
    refreshPreset();
    say(`Harmonic Thread, ${presetName}`);
    redraw = true;
}

function tick() {
    ++clock;
    serviceEdits();
    if (clock % 12 === 0) {
        if (!pages.length) { pages = json('page_names'); redraw = redraw || pages.length > 0; }
        refreshPreset();
    }
    if (overlay && clock >= overlay.until) { overlay = null; redraw = true; }
    if (redraw) { redraw = false; draw(); }
}

function onMidiMessageInternal(data) {
    if (!data || data.length < 3) return;
    const status = data[0] & 0xf0, control = data[1], value = data[2];
    if (status === 0x90 && value > 0 && control < 8) {
        const knob = knobControl(control);
        if (knob) showValue(knob);
        return;
    }
    if (isCapacitiveTouchMessage(data) || status !== 0xb0) return;
    if (control === shiftButton) { shifted = value > 0; return; }
    if (control >= firstKnob && control < firstKnob + 8) {
        edit(knobControl(control - firstKnob), shifted ? decodeDelta(value) : decodeAcceleratedDelta(value, control));
        return;
    }
    const view = currentMenu();
    if (control === jog) {
        const delta = decodeDelta(value);
        if (!delta) return;
        if (view) {
            if (editing) edit(view.items[view.cursor], shifted ? delta : decodeAcceleratedDelta(value, jog));
            else { view.cursor = modulo(view.cursor + delta, view.items.length); speakRow(view.items[view.cursor]); }
        } else if (shifted && pages.length) {
            page = modulo(page + delta, pages.length);
            say(pages[page]);
        } else if (!shifted) {
            const count = presetBank === 2 ? 8 : 128;
            presetNumber = modulo(presetNumber + delta, count);
            const item = entries(presetBank, Math.floor(presetNumber / 8))[presetNumber % 8];
            if (item) select(item[0]);
        }
        redraw = true;
    } else if (value > 0 && (control === click || control === menu)) {
        overlay = null;
        if (!view) mainMenu();
        else if (control === menu) up();
        else {
            const item = view.items[view.cursor];
            if (shifted) say(item.help || item.label);
            else if (item.open) item.open();
            else if (item.run) item.run();
            else if (editing) up();
            else if (item.key) { editing = true; say(`Editing ${item.label}, ${valueOf(item.key)}`); }
        }
        redraw = true;
    }
}

globalThis.chain_ui = { init, tick, onMidiMessageInternal, onMidiMessageExternal() {} };
