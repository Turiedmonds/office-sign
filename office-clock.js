/* Office Sign clock extension over OpenDisplay's existing SEC2 session. */
class OfficeClock {
    constructor() {
        this.pending = null;
    }

    receive(bytes) {
        if (this.pending && bytes[1] === this.pending.opcode) this.pending.resolve(bytes);
    }

    disconnect() {
        this.pending?.reject(new Error('Display disconnected'));
    }

    async exchange(link, frame) {
        if (!link?.isConnected || link.sec2Result !== 'sec2' || !link.sec2Link?.sealed) {
            throw new Error('Connect to the display over secure Bluetooth');
        }
        if (this.pending) throw new Error('Clock request already active');

        let timeout;
        try {
            return await new Promise((resolve, reject) => {
                this.pending = {opcode: frame[1], resolve, reject};
                timeout = setTimeout(() => reject(new Error('Clock response timed out')), 3000);
                link.sendCommand(frame).catch(reject);
            });
        } finally {
            clearTimeout(timeout);
            this.pending = null;
        }
    }

    async request(link, epoch) {
        const frame = new Uint8Array(epoch === undefined ? 3 : 7);
        frame.set([0, 0x60, 1]);
        if (epoch !== undefined) new DataView(frame.buffer).setUint32(3, epoch, true);
        const reply = await this.exchange(link, frame);
        if (reply[0] === 0xff && reply.length === 2) return {state: 'unsupported'};
        if (reply[0] === 0xff && reply[2] === 2) throw new Error('RTC write or verification failed');
        if (reply.length !== 8 || reply[0] !== 0 || reply[2] !== 1 || reply[3] > 2) {
            throw new Error('Unexpected clock response');
        }
        const state = ['invalid', 'valid', 'unreachable'][reply[3]];
        const utc = new DataView(reply.buffer, reply.byteOffset, reply.byteLength).getUint32(4, true);
        if (state === 'valid' && (utc < 1767225600 || utc >= 4102444800)) {
            throw new Error('Display returned an out-of-range clock reading');
        }
        return {state, utc};

    }

    async scheduleMessage(link, operation, payload = []) {
        const frame = new Uint8Array(4 + payload.length);
        frame.set([0, 0x61, 1, operation]);
        frame.set(payload, 4);
        const reply = await this.exchange(link, frame);
        if (reply[0] === 0xff && reply.length === 2) throw new Error('Schedule storage is unavailable on this firmware.');
        if (reply[0] === 0xff && reply[2] === 2) throw new Error('Display could not save the schedule.');
        if (reply[0] === 0xff && reply[2] === 3) throw new Error('Override needs a valid device clock and schedule.');
        const expected = operation === 4 ? 43 : 8;
        if (reply.length !== expected || reply[0] !== 0 || reply[2] !== 1 || reply[3] !== operation) {
            throw new Error('Unexpected schedule response.');
        }
        const data = new DataView(reply.buffer, reply.byteOffset, reply.byteLength);
        if (operation !== 4) return data.getUint32(4, true);
        return {
            enabled: Boolean(reply[4] & 1), valid: Boolean(reply[4] & 2),
            overridden: Boolean(reply[4] & 4), refreshError: Boolean(reply[4] & 8),
            wakeReason: reply[5], revision: data.getUint32(7, true),
            nextAt: data.getUint32(11, true), expires: data.getUint32(15, true),
            sleepSeconds: data.getUint32(19, true), overrideUntil: data.getUint32(23, true),
            nextSleep: data.getUint32(27, true), nextWake: data.getUint32(31, true),
            explicitWake: data.getUint32(35, true), lastSync: data.getUint32(39, true)
        };
    }

    async powerReport(link) {
        const chunks = [];
        for (let page = 0; page < 43; ++page) {
            const frame = Uint8Array.of(0, 0x62, 1, page);
            const reply = await this.exchange(link, frame);
            if (reply[0] === 0xff) throw new Error('The display did not provide a power report.');
            if (reply.length < 6 || reply.length > 101 || reply[0] !== 0 ||
                reply[2] !== 1 || reply[3] !== page || reply[4] > 1) {
                throw new Error('Unexpected power report response.');
            }
            chunks.push(...reply.subarray(5));
            if (!reply[4]) return new TextDecoder().decode(Uint8Array.from(chunks));
        }
        throw new Error('Power report exceeded its size limit.');
    }

    async saveSchedule(link, record, revision) {
        const offsetBytes = offset => [offset & 255, offset >>> 8];
        for (let offset = 0; offset < record.length;) {
            const chunk = record.subarray(offset, offset + 64);
            const acknowledged = await this.scheduleMessage(link, 1, [...offsetBytes(offset), ...chunk]);
            offset += chunk.length;
            if (acknowledged !== offset) throw new Error('Display acknowledged the wrong schedule offset.');
        }
        const committed = await this.scheduleMessage(link, 2, offsetBytes(record.length));
        const confirmed = await this.scheduleMessage(link, 0);
        if (committed !== revision || confirmed !== revision) {
            throw new Error('Could not confirm the saved schedule revision.');
        }
    }
}
