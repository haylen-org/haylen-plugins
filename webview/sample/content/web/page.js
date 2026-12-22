// The script of the page of the sample, which tells the app that it is ready, sends the taps of its button and answers every message of the app.
class SamplePage {
    constructor(document, channel) {
        this.document = document;
        this.channel = channel;
        this.taps = 0;
    }

    static start(target) {
        const page = new SamplePage(target.document, target.haylen);
        page.listen();
    }

    listen() {
        this.document.getElementById('tap').addEventListener('click', () => this.tap());
        this.channel.addEventListener('message', (event) => this.receive(event.data));
        this.channel.postMessage({ kind: 'ready' });
    }

    tap() {
        this.taps += 1;
        this.channel.postMessage({ kind: 'tap', count: this.taps });
    }

    receive(data) {
        this.document.getElementById('received').textContent = `The app sent: ${data.text}`;
        this.channel.postMessage({ kind: 'answer', text: `Got "${data.text}"` });
    }
}

SamplePage.start(window);
