/* Compile a rolling window of local working hours into UTC device transitions. */
const OfficeSchedule = (() => {
    const zone = new Intl.DateTimeFormat('en-GB', {
        timeZone: 'Pacific/Auckland', hourCycle: 'h23',
        year: 'numeric', month: '2-digit', day: '2-digit', hour: '2-digit', minute: '2-digit'
    });
    const dayMs = 86400000;
    const active = 0;
    const sleep = 1;
    const offAwake = 2;
    const images = Object.freeze({in: 0, closed: 1, leave: 2, wfh: 3, away: 4});

    function localFields(ms) {
        return Object.fromEntries(zone.formatToParts(ms).map(({type, value}) => [type, Number(value)]));
    }

    function localMinute(ms) {
        const {year, month, day, hour, minute} = localFields(ms);
        return Date.UTC(year, month - 1, day, hour, minute);
    }

    function utcAt(day, time) {
        const [hour, minute] = time.split(':').map(Number);
        const target = day + (hour * 60 + minute) * 60000;
        const offsets = new Set([day - dayMs, day + dayMs].map(ms => localMinute(ms) - ms));
        const candidates = Array.from(offsets, offset => target - offset).sort((a, b) => a - b);
        // On the autumn repeat choose the first occurrence. In the spring gap,
        // move the boundary forward by the size of the gap.
        return candidates.find(ms => localMinute(ms) === target) ??
               candidates.find(ms => localMinute(ms) > target);
    }

    function compile(settings, absences, holidayDates, now = Date.now()) {
        const clockTime = /^(?:[01]\d|2[0-3]):[0-5]\d$/;
        if (!clockTime.test(settings.start) || !clockTime.test(settings.end) ||
            settings.start >= settings.end || !settings.days.length ||
            settings.days.some(d => !Number.isInteger(d) || d < 0 || d > 6)) {
            throw new Error('Select working days and a finish after start.');
        }

        const {year, month, day} = localFields(now);
        const today = Date.UTC(year, month - 1, day);
        const from = Math.floor(now / 1000);
        const until = utcAt(today + 42 * dayMs, '00:00') / 1000;
        const holidays = new Map();
        const daily = date => {
            const iso = new Date(date).toISOString().slice(0, 10);
            const weekday = new Date(date).getUTCDay();
            const y = Number(iso.slice(0, 4));
            if (settings.holidays && !holidays.has(y)) holidays.set(y, new Set(holidayDates(y)));
            const working = settings.days.includes(weekday) && !holidays.get(y)?.has(iso);
            // Keep the original calendar's saved order if imported ranges overlap.
            const absence = absences.find(a => a.from <= iso && iso <= a.to);
            return {working, absence};
        };

        const events = [];
        let initial = {mode: active, image: images.closed};
        function add(ms, mode, image) {
            const at = ms / 1000;
            if (at <= from) {
                initial = {mode, image};
            } else if (at < until) {
                if (events.at(-1)?.at === at) events.pop();
                const previous = events.at(-1) ?? initial;
                if (previous.mode !== mode || previous.image !== image) events.push({at, mode, image});
            }
        }

        const off = settings.deepSleep ? sleep : offAwake;
        let nextWorkingAbsence;
        const nextAbsences = new Map();
        for (let i = 49; i >= -14; --i) {
            const cursor = today + i * dayMs;
            nextAbsences.set(cursor, nextWorkingAbsence);
            const entry = daily(cursor);
            if (entry.working) nextWorkingAbsence = entry.absence;
        }
        for (let i = -14; i < 42; ++i) {
            const cursor = today + i * dayMs;
            const {working, absence} = daily(cursor);
            if (!working) continue;
            if (absence) {
                add(utcAt(cursor, '00:00'), off, images[absence.kind] ?? images.away);
                continue;
            }
            const start = utcAt(cursor, settings.start);
            const finish = utcAt(cursor, settings.end);
            if (start < finish) add(start, active, images[settings.morning] ?? images.in);
            const upcoming = nextAbsences.get(cursor);
            const evening = upcoming?.early ? images[upcoming.kind] ?? images.away :
                                              images[settings.evening] ?? images.closed;
            add(finish, off, evening);
        }
        if (events.length > 128) throw new Error('Schedule exceeds the display event limit.');
        return {enabled: Boolean(settings.auto), from, until, initial, events};
    }

    function encode(schedule, revision) {
        if (!Number.isInteger(revision) || revision < 1 || revision > 0xffffffff) {
            throw new Error('Invalid schedule revision.');
        }
        const bytes = new Uint8Array(16 + 6 * schedule.events.length);
        const view = new DataView(bytes.buffer);
        bytes.set([1, Number(schedule.enabled), schedule.initial.mode, schedule.initial.image]);
        view.setUint32(4, revision, true);
        view.setUint32(8, schedule.from, true);
        view.setUint32(12, schedule.until, true);
        schedule.events.forEach((event, index) => {
            const offset = 16 + 6 * index;
            view.setUint32(offset, event.at, true);
            bytes.set([event.mode, event.image], offset + 4);
        });
        return bytes;
    }

    return {compile, encode, utcAt};
})();
