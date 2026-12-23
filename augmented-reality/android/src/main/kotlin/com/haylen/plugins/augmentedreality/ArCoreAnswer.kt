package com.haylen.plugins.augmentedreality

// The answer to a question of the engine part of the plugin, which waits until the main thread writes it and which the engine part reads from its own thread.
class ArCoreAnswer {
    // One of the constants below, whose numbers are the order of the states of `ArInquiry` in the engine part.
    @Volatile
    var state = WAITING
        private set

    // The sentence that says why, for a state that refuses.
    @Volatile
    var message = ""
        private set

    // Writes the message first, since the engine part reads it once the state changed.
    fun give(value: Int, reason: String) {
        message = reason
        state = value
    }

    companion object {
        const val WAITING = 0
        const val GRANTED = 1
        const val PROMPT = 2
        const val DENIED = 3
        const val UNSUPPORTED = 4
        const val FAILED = 5
    }
}
