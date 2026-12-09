/* Office Sign clock extension over OpenDisplay's existing SEC2 session. */
class OfficeClock {
    constructor() {
        this.pending = null;
    }

    receive(bytes) {
        if (bytes[1] === 0x60) this.pending?.resolve(bytes);
    }

    disconnect() {
        this.pending?.reject(new Error('Display disconnected'));
    }

    async request(link, epoch) {
        if (!link?.isConnected || link.sec2Result !== 'sec2' || !link.sec2Link?.sealed) {
            throw new Error('Connect to the display over secure Bluetooth');
        }
        if (this.pending) throw new Error('Clock request already active');

        const frame = new Uint8Array(epoch === undefined ? 3 : 7);
        frame.set([0, 0x60, 1]);
        if (epoch !== undefined) new DataView(frame.buffer).setUint32(3, epoch, true);
        let timeout;
        try {
            const reply = await new Promise((resolve, reject) => {
                this.pending = {resolve, reject};
                timeout = setTimeout(() => reject(new Error('Clock response timed out')), 3000);
                link.sendCommand(frame).catch(reject);
            });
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
        } finally {
            clearTimeout(timeout);
            this.pending = null;
        }
    }
}
