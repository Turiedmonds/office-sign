const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const {compile, encode, utcAt} = vm.runInNewContext(
    fs.readFileSync(require.resolve('../office-schedule.js'), 'utf8') + '\nOfficeSchedule'
);
const settings = {start: '08:00', end: '17:00', days: [1, 2, 3, 4, 5], holidays: true,
                  auto: true, deepSleep: true};
const noHolidays = () => [];
const iso = timestamp => new Date(timestamp * 1000).toISOString();
const monday = Date.parse('2026-12-07T00:00:00+13:00');
const schedule = compile(settings, [], () => ['2026-12-08'], monday);
assert.equal(schedule.initial.mode, 1);
assert.equal(iso(schedule.events[0].at), '2026-12-06T19:00:00.000Z');
assert.equal(iso(schedule.events[1].at), '2026-12-07T04:00:00.000Z');
assert.equal(iso(schedule.events[2].at), '2026-12-08T19:00:00.000Z');
const friday = Date.parse('2026-12-11T17:00:00+13:00');
const weekend = compile(settings, [], noHolidays, friday);
assert.equal(weekend.initial.mode, 1);
assert.equal(iso(weekend.events[0].at), '2026-12-13T19:00:00.000Z');

const start = Date.parse('2027-09-26T00:00:00Z');
const end = Date.parse('2027-04-04T00:00:00Z');
assert.equal(new Date(utcAt(start, '02:30')).toISOString(), '2027-09-25T14:30:00.000Z');
assert.equal(new Date(utcAt(end, '02:30')).toISOString(), '2027-04-03T13:30:00.000Z');
const absence = compile(settings, [
    {from: '2026-12-08', to: '2026-12-08', kind: 'leave', early: true},
    {from: '2026-12-09', to: '2026-12-09', kind: 'wfh'}
], noHolidays, monday);
assert.equal(absence.events[1].image, 2);
assert.equal(absence.events[2].image, 3);
assert.equal(absence.events[3].image, 0);
assert.equal(compile({...settings, deepSleep: false}, [], noHolidays, friday).initial.mode, 0);
assert.equal(compile({...settings, auto: false}, [], noHolidays, friday).enabled, false);

const packet = encode({enabled: true, from: 1784002816, until: 1784002936,
    initial: {mode: 1, image: 1}, events: [{at: 1784002876, mode: 0, image: 0}]}, 1);
assert.equal(Buffer.from(packet).toString('hex'), '010101010100000000b9556a78b9556a3cb9556a0000');
