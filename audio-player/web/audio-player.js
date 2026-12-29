// Web part of the Audio Player plugin. It plays the queue of remote items with audio elements of the page, which stream and buffer through the browser and its HTTP cache, also while the page is in the background, where a browser may suspend the audio context of the mixer, and in the Worker mode, since the module runs on the page. A second element loads the item that follows, so the next item starts as the current one ends. The Media Session API shows the queue, or what the mixer of the app plays, in the controls of the browser and the system, whose actions reach the app.
export default class AudioPlayerPlugin {
    // The actions of the Media Session API for the names of the commands of the Lua API.
    static kActions = { play: "play", pause: "pause", stop: "stop", next: "nexttrack", previous: "previoustrack", seek: "seekto" };
    static kProgressInterval = 500;
    static kRestartWindow = 3;

    start(context) {
        this.context = context;
        this.items = [];
        this.order = [];
        this.slot = -1;
        this.playing = false;
        this.ended = false;
        this.rate = 1;
        this.repeat = "off";
        this.shuffle = false;
        this.mixer = null;
        this.mixerItem = null;
        this.artworkUrl = null;
        this.current = this.makeElement();
        this.upcoming = this.makeElement();
        this.upcomingSlot = -1;
        this.progress = setInterval(() => this.report(), AudioPlayerPlugin.kProgressInterval);
        this.setActions();

        // The mixer ends with its app and so do the controls that show it, while the queue of the page plays on.
        context.on("appStopping", () => {
            if (this.mixer) {
                this.hideMixer();
            }
        });

        const methods = {
            attach: () => ({ library: false, items: this.items.map((item) => this.fields(item)), status: this.status() }),
            setQueue: (params) => this.setQueue(params.items, params.index, params.position, params.play),
            add: (params) => this.add(params.items, params.index),
            remove: (params) => this.remove(params.index),
            move: (params) => this.move(params.from, params.to),
            play: () => this.play(),
            pause: () => this.pause(),
            stop: () => this.stopQueue(),
            seek: (params) => this.seek(params.position),
            skipTo: (params) => this.skipTo(params.index, params.position),
            next: () => this.next(),
            previous: () => this.previous(),
            setRate: (params) => this.setRate(params.rate),
            setRepeat: (params) => this.setRepeat(params.repeat),
            setShuffle: (params) => this.setShuffle(params.shuffle),
            showMixer: (params) => this.showMixer(params),
            hideMixer: () => this.hideMixer(),
        };
        for (const [method, handler] of Object.entries(methods)) {
            context.addHandler(method, (params) => handler(params || {}) ?? null);
        }
    }

    stop() {
        clearInterval(this.progress);
        for (const element of [this.current, this.upcoming]) {
            element.pause();
            element.removeAttribute("src");
        }
        this.releaseArtwork();
    }

    makeElement() {
        const element = new Audio();
        element.preload = "auto";
        element.addEventListener("ended", () => element === this.current && this.finish());
        element.addEventListener("playing", () => element === this.current && this.changed());
        element.addEventListener("waiting", () => element === this.current && this.changed());
        element.addEventListener("error", () => element === this.current && this.fail(element.error ? element.error.message : ""));
        return element;
    }

    get index() {
        return this.slot >= 0 && this.slot < this.order.length ? this.order[this.slot] : -1;
    }

    status() {
        const state = this.items.length === 0 ? "idle" : this.ended ? "ended" : this.playing ? "playing" : "paused";
        const duration = this.duration();
        return {
            state,
            buffering: this.playing && this.current.readyState < HTMLMediaElement.HAVE_FUTURE_DATA,
            index: this.index,
            position: this.current.currentTime || 0,
            duration,
            rate: this.rate,
            repeat: this.repeat,
            shuffle: this.shuffle,
        };
    }

    duration() {
        const seconds = this.current.duration;
        if (Number.isFinite(seconds) && seconds > 0) {
            return seconds;
        }
        const item = this.items[this.index];
        return item ? item.duration || 0 : 0;
    }

    fields(item) {
        return { id: item.id, title: item.title, artist: item.artist, album: item.album, duration: item.duration, url: item.url };
    }

    changed() {
        if (this.mixer) {
            return;
        }
        const status = this.status();
        this.context.emit("status", status);
        const item = this.items[this.index];
        if (item) {
            this.show(item, status);
        } else {
            this.clearControls();
        }
    }

    report() {
        if (this.mixer || !this.playing || this.index < 0) {
            return;
        }
        const ranges = this.current.buffered;
        const buffered = ranges.length > 0 ? ranges.end(ranges.length - 1) : 0;
        this.context.emit("progress", { position: this.current.currentTime || 0, duration: this.duration(), buffered });
    }

    // The play order lists the indexes of the items, with the first item in front once the queue shuffles.
    arrange(first) {
        this.order = this.items.map((_, index) => index);
        if (this.shuffle) {
            for (let index = this.order.length - 1; index > 0; index -= 1) {
                const other = Math.floor(Math.random() * (index + 1));
                [this.order[index], this.order[other]] = [this.order[other], this.order[index]];
            }
            const place = this.order.indexOf(first);
            if (place > 0) {
                [this.order[0], this.order[place]] = [this.order[place], this.order[0]];
            }
        }
        this.slot = Math.max(0, this.order.indexOf(first));
    }

    following() {
        if (this.repeat === "one") {
            return this.slot;
        }
        if (this.slot + 1 < this.order.length) {
            return this.slot + 1;
        }
        return this.repeat === "all" && this.order.length > 0 ? 0 : -1;
    }

    setQueue(items, index, position, play) {
        this.useQueue();
        this.items = items;
        if (items.length === 0) {
            this.clear();
            return;
        }
        this.arrange(index);
        this.load(position, play);
    }

    add(items, index) {
        const current = this.index;
        this.items.splice(index, 0, ...items);
        this.order = this.order.map((value) => (value >= index ? value + items.length : value));
        const added = items.map((_, offset) => index + offset);
        if (this.shuffle) {
            for (const value of added) {
                this.order.splice(this.slot + 1 + Math.floor(Math.random() * (this.order.length - this.slot)), 0, value);
            }
        } else {
            this.order.splice(index, 0, ...added);
        }
        this.slot = this.order.indexOf(current >= index ? current + items.length : current);
        this.preloadFollowing();
        this.changed();
    }

    remove(index) {
        const current = this.index;
        this.items.splice(index, 1);
        this.order = this.order.filter((value) => value !== index).map((value) => (value > index ? value - 1 : value));
        if (this.items.length === 0) {
            this.clear();
            return;
        }
        if (current === index) {
            this.slot = Math.min(this.slot, this.order.length - 1);
            this.load(0, this.playing);
            return;
        }
        this.slot = this.order.indexOf(current > index ? current - 1 : current);
        this.preloadFollowing();
        this.changed();
    }

    move(from, to) {
        const current = this.index;
        const shift = (value) => {
            if (value === from) {
                return to;
            }
            if (from < to && value > from && value <= to) {
                return value - 1;
            }
            if (to < from && value >= to && value < from) {
                return value + 1;
            }
            return value;
        };
        this.items.splice(to, 0, this.items.splice(from, 1)[0]);
        this.order = this.shuffle ? this.order.map(shift) : this.items.map((_, index) => index);
        this.slot = this.order.indexOf(shift(current));
        this.preloadFollowing();
        this.changed();
    }

    // Plays the current item from the position, with the element that loaded it ahead when there is one.
    load(position, play) {
        const item = this.items[this.index];
        this.ended = false;
        if (this.upcomingSlot === this.slot && this.upcoming.src === item.url) {
            [this.current, this.upcoming] = [this.upcoming, this.current];
        } else {
            this.current.src = item.url;
        }
        this.upcoming.pause();
        this.upcoming.removeAttribute("src");
        this.upcomingSlot = -1;
        this.current.playbackRate = this.rate;
        this.current.currentTime = position;
        this.playing = play;
        if (play) {
            this.playCurrent();
        } else {
            this.current.pause();
        }
        this.preloadFollowing();
        this.changed();
    }

    // A browser refuses to play before the person touched, clicked or pressed a key on the page, which the app hears as a failure with the code "denied".
    playCurrent() {
        this.current.play().catch((error) => {
            if (error.name === "AbortError") {
                return;
            }
            this.playing = false;
            this.context.emit("failed", { index: this.index, code: error.name === "NotAllowedError" ? "denied" : "failed", message: error.message });
            this.changed();
        });
    }

    preloadFollowing() {
        const following = this.following();
        if (following < 0 || following === this.slot) {
            this.upcomingSlot = -1;
            return;
        }
        this.upcomingSlot = following;
        this.upcoming.src = this.items[this.order[following]].url;
    }

    finish() {
        const following = this.following();
        if (following < 0) {
            this.playing = false;
            this.ended = true;
            this.changed();
            return;
        }
        this.slot = following;
        this.load(0, true);
    }

    fail(message) {
        this.playing = false;
        this.context.emit("failed", { index: this.index, code: "failed", message: message || "The item could not be played." });
        this.changed();
    }

    play() {
        if (this.items.length === 0) {
            return;
        }
        if (this.ended) {
            this.slot = 0;
            this.load(0, true);
            return;
        }
        this.playing = true;
        this.playCurrent();
        this.changed();
    }

    pause() {
        this.playing = false;
        this.current.pause();
        this.changed();
    }

    // A stop keeps the queue and goes back to the start of the current item.
    stopQueue() {
        this.playing = false;
        this.current.pause();
        this.current.currentTime = 0;
        this.changed();
    }

    seek(position) {
        this.current.currentTime = position;
        this.changed();
    }

    skipTo(index, position) {
        this.slot = this.order.indexOf(index);
        this.load(position, this.playing || this.ended);
    }

    next() {
        if (this.slot + 1 < this.order.length) {
            this.slot += 1;
        } else if (this.repeat === "all") {
            this.slot = 0;
        } else {
            return;
        }
        this.load(0, this.playing);
    }

    previous() {
        if (this.current.currentTime > AudioPlayerPlugin.kRestartWindow || (this.slot === 0 && this.repeat !== "all")) {
            this.seek(0);
            return;
        }
        this.slot = this.slot > 0 ? this.slot - 1 : this.order.length - 1;
        this.load(0, this.playing);
    }

    // The audio element keeps the pitch while it plays faster.
    setRate(rate) {
        this.rate = rate;
        this.current.playbackRate = rate;
        this.changed();
    }

    setRepeat(mode) {
        this.repeat = mode;
        this.preloadFollowing();
        this.changed();
    }

    setShuffle(shuffle) {
        if (this.shuffle === shuffle) {
            return;
        }
        this.shuffle = shuffle;
        this.arrange(this.index);
        this.preloadFollowing();
        this.changed();
    }

    clear() {
        for (const element of [this.current, this.upcoming]) {
            element.pause();
            element.removeAttribute("src");
        }
        this.items = [];
        this.order = [];
        this.slot = -1;
        this.upcomingSlot = -1;
        this.playing = false;
        this.ended = false;
        this.changed();
    }

    // The mixer plays the queue, so the elements stop and the controls show what the Lua API tells, keeping the item it sent last.
    showMixer(params) {
        if (!this.mixer) {
            this.clear();
        }
        this.mixer = params;
        if (params.item) {
            this.mixerItem = params.item;
        }
        if (!this.mixerItem || params.state === "idle") {
            this.clearControls();
            return;
        }
        this.show(this.mixerItem, params);
    }

    hideMixer() {
        this.mixer = null;
        this.mixerItem = null;
        this.clearControls();
    }

    useQueue() {
        this.mixer = null;
        this.mixerItem = null;
    }

    releaseArtwork() {
        if (this.artworkUrl) {
            URL.revokeObjectURL(this.artworkUrl);
            this.artworkUrl = null;
        }
    }

    // A browser without the Media Session API shows no controls, while the queue still plays.
    show(item, status) {
        if (!("mediaSession" in navigator)) {
            return;
        }
        const session = navigator.mediaSession;
        if (!session.metadata || session.metadata.title !== item.title || this.shownItem !== item) {
            this.shownItem = item;
            this.releaseArtwork();
            if (item.artwork && item.artwork.length > 0) {
                this.artworkUrl = URL.createObjectURL(new Blob([item.artwork]));
            }
            const source = this.artworkUrl || item.artworkUrl;
            session.metadata = new MediaMetadata({ title: item.title, artist: item.artist, album: item.album, artwork: source ? [{ src: source }] : [] });
        }
        session.playbackState = status.state === "playing" ? "playing" : "paused";
        if (status.duration > 0 && session.setPositionState) {
            session.setPositionState({ duration: status.duration, position: Math.min(status.position, status.duration), playbackRate: status.rate });
        }
    }

    clearControls() {
        if (!("mediaSession" in navigator) || !navigator.mediaSession.metadata) {
            return;
        }
        this.releaseArtwork();
        this.shownItem = null;
        navigator.mediaSession.metadata = null;
        navigator.mediaSession.playbackState = "none";
    }

    // Each action plays on the queue of the elements, or reaches the mixer through the Lua API, and the app hears every one as a command.
    setActions() {
        if (!("mediaSession" in navigator)) {
            return;
        }
        for (const [command, action] of Object.entries(AudioPlayerPlugin.kActions)) {
            // A browser that lacks an action throws, and the action is then not offered there.
            try {
                navigator.mediaSession.setActionHandler(action, (details) => this.receive(command === "seek" ? { command, position: details.seekTime || 0 } : { command }));
            } catch {
                continue;
            }
        }
    }

    receive(command) {
        if (!this.mixer) {
            const actions = { play: () => this.play(), pause: () => this.pause(), stop: () => this.stopQueue(), next: () => this.next(), previous: () => this.previous(), seek: () => this.seek(command.position) };
            actions[command.command]();
        }
        this.context.emit("command", command);
    }
}
