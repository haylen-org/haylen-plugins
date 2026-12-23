import { schema, t } from "@colyseus/schema";

// A runner of the meadow, a player or a robot. The place travels as 64-bit floats, so the client predicts it to the bit, and `rest` counts the steps until the next dash.
export class Runner extends schema({ name: t.string(), color: t.uint8(), score: t.uint16(), x: t.float64(), y: t.float64(), rest: t.uint8() }, "Runner") {}

export class Firefly extends schema({ x: t.uint16(), y: t.uint16() }, "Firefly") {}

export class MeadowState extends schema({ runners: t.map(Runner), fireflies: t.map(Firefly), resting: t.boolean(), secondsLeft: t.uint8() }, "MeadowState") {}

// What a player wants in one step: the direction in hundredths and whether to dash.
export class MoveInput extends schema({ x: t.int8(), y: t.int8(), dash: t.boolean() }, "MoveInput") {}
