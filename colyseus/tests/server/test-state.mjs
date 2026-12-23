import { schema, t } from "@colyseus/schema";

// A point of the state, the structure that the other types refer to.
export class TestPoint extends schema({ x: t.number(), y: t.float32() }, "TestPoint") {}

// An item of the collections of the state.
export class TestItem extends schema({ name: t.string(), count: t.int32(), at: t.ref(TestPoint) }, "TestItem") {
    static make(name, count, x, y) {
        const item = new TestItem();
        item.name = name;
        item.count = count;
        item.at = new TestPoint();
        item.at.x = x;
        item.at.y = y;
        return item;
    }
}

// The state of the test room, with a field of every type and a collection of every kind.
export class TestState extends schema({
    stage: t.uint8(),
    text: t.string(),
    flag: t.boolean(),
    number: t.number(),
    int8: t.int8(),
    uint8: t.uint8(),
    int16: t.int16(),
    uint16: t.uint16(),
    int32: t.int32(),
    uint32: t.uint32(),
    int64: t.int64(),
    uint64: t.uint64(),
    float32: t.float32(),
    float64: t.float64(),
    bigint64: t.bigint64(),
    biguint64: t.biguint64(),
    heading: t.quantized({ min: -1, max: 1, bits: 16 }),
    origin: t.ref(TestPoint),
    items: t.map(TestItem),
    line: t.array(TestItem),
    scores: t.array("int32"),
    tags: t.set("string"),
    log: t.collection("string"),
    players: t.map("string"),
    beat: t.uint32().unreliable()
}, "TestState") {
    // Writes the values that the tests read after they join.
    fill() {
        this.stage = 1;
        this.text = "olá, 世界";
        this.flag = true;
        this.number = 1.5;
        this.int8 = -128;
        this.uint8 = 255;
        this.int16 = -32768;
        this.uint16 = 65535;
        this.int32 = -2147483648;
        this.uint32 = 4294967295;
        this.int64 = -9007199254740991;
        this.uint64 = 9007199254740991;
        this.float32 = 0.25;
        this.float64 = 0.1;
        this.bigint64 = -9223372036854775808n;
        this.biguint64 = 9223372036854775807n;
        this.heading = 1;
        this.origin = new TestPoint();
        this.origin.x = 3;
        this.origin.y = -4.5;
        this.items.set("sword", TestItem.make("Sword", 1, 10, 20));
        this.items.set("arrow", TestItem.make("Arrow", 30, 11, 21));
        this.line.push(TestItem.make("First", 1, 1, 1), TestItem.make("Second", 2, 2, 2), TestItem.make("Third", 3, 3, 3));
        this.scores.push(5, -7, 300000);
        this.tags.add("red");
        this.tags.add("fast");
        this.log.add("start");
        this.beat = 0;
    }

    // Makes in one patch every kind of change that a patch holds: fields, a structure that another replaces, items that come, change, move and go, and an item that goes before a patch ever held it.
    change() {
        this.stage = 2;
        this.text = "changed";
        this.flag = false;
        this.number = -200;
        this.heading = -1;
        this.origin = new TestPoint();
        this.origin.x = 7;
        this.origin.y = 8.5;
        this.items.delete("sword");
        this.items.get("arrow").count = 29;
        this.items.set("ghost", TestItem.make("Ghost", 1, 13, 23));
        this.items.delete("ghost");
        this.items.set("bow", TestItem.make("Bow", 1, 12, 22));
        this.line.splice(1, 1);
        this.line.push(TestItem.make("Fourth", 4, 4, 4));
        this.scores.unshift(9);
        this.tags.delete("red");
        this.tags.add("calm");
        this.log.add("change");
    }

    // Empties every collection.
    clear() {
        this.stage = 3;
        this.items.clear();
        this.line.clear();
        this.scores.clear();
        this.tags.clear();
        this.log.clear();
    }
}

// The input of a client of the room.
export class TestInput extends schema({ step: t.uint32(), x: t.float32(), jump: t.boolean() }, "TestInput") {}
