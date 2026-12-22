package com.haylen.plugins.carapp

// A call that the car display refuses, which answers the promise of the Lua API with its sentence and code, the same codes as on CarPlay.
class CarAppFailure(message: String, val code: String) : Exception(message) {
    companion object {
        fun noRoot() = CarAppFailure("The car shows no root template yet. Show one with \"setRootAsync\" first.", "nothingToShow")

        fun depth(count: Int) = CarAppFailure("The car shows $count templates already, the most that the category of the app allows. Pop one first.", "depth")

        fun unknownTemplate(id: String) = CarAppFailure("The car shows no template of the id \"$id\". Show it with \"setRootAsync\" or \"pushAsync\" first.", "unknownTemplate")

        fun nothingToShow(message: String) = CarAppFailure(message, "nothingToShow")
    }
}
