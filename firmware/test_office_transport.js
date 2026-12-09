const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');

const Channel = vm.runInNewContext(
    fs.readFileSync(require.resolve('../office-clock.js'), 'utf8') + '\nOfficeClock',
    {setTimeout, clearTimeout, TextDecoder}
);

async function test() {
    const channel = new Channel();
    const utc = 1784002816;
    let saved = 0;
    let uploaded = [];
    const link = {
        isConnected: true, sec2Result: 'sec2', sec2Link: {sealed: true},
        async sendCommand(frame) {
            const op = frame[3];
            const respond = (value, state) => {
                const reply = new Uint8Array([0, frame[1], 1, state, 0, 0, 0, 0]);
                new DataView(reply.buffer).setUint32(4, value, true);
                channel.receive(reply);
            };
            if (frame[1] === 0x60) {
                if (frame.length === 7) {
                    assert.equal(new DataView(frame.buffer).getUint32(3, true), utc);
                }
                respond(utc, 1);
            } else if (op === 1) {
                assert.equal(frame[4] + frame[5] * 256, uploaded.length);
                assert.ok(frame.length <= 70);
                uploaded.push(...frame.slice(6));
                respond(uploaded.length, op);
            } else if (op === 2) {
                assert.equal(frame[4] + frame[5] * 256, uploaded.length);
                saved = new DataView(Uint8Array.from(uploaded).buffer).getUint32(4, true);
                respond(saved, op);
            } else {
                respond(saved, op);
            }
        }
    };
    assert.equal((await channel.request(link, utc)).utc, utc);
    assert.equal(await channel.scheduleMessage(link, 0), 0);
    const record = Uint8Array.from({length: 160}, (_, i) => i);
    new DataView(record.buffer).setUint32(4, 7, true);
    await channel.saveSchedule(link, record, 7);
    assert.deepEqual(uploaded, Array.from(record));
    await assert.rejects(channel.request({...link, sec2Link: {sealed: false}}), /secure Bluetooth/);
    const oldLink = {...link, async sendCommand() { channel.receive(Uint8Array.of(0xff, 0x60)); }};
    assert.equal((await channel.request(oldLink)).state, 'unsupported');
    const reportLink = {...link, async sendCommand(frame) {
        assert.equal(frame[1], 0x62);
        const page = frame[3];
        channel.receive(Uint8Array.of(0, 0x62, 1, page, page === 0 ? 1 : 0, page === 0 ? 65 : 66));
    }};
    assert.equal(await channel.powerReport(reportLink), 'AB');
    const invalidReport = {...link, async sendCommand() {
        channel.receive(Uint8Array.of(0, 0x62, 1, 8, 0, 65));
    }};
    await assert.rejects(channel.powerReport(invalidReport), /Unexpected power report/);
    const droppingLink = {...link, async sendCommand() { channel.disconnect(); }};
    await assert.rejects(channel.request(droppingLink), /disconnected/);
}
test().catch(error => {
    console.error(error);
    process.exitCode = 1;
});
