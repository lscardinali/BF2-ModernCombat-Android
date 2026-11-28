package com.lscardinali.bf2mc

import android.content.Context
import java.io.File

// <internal files>/user/settings.toml, where app_main.cpp looks for the user folder whatever volume holds the game.
// Renderer::Init reads it when the game starts.
class GameSettings(context: Context) {
    private val file: File = File(File(context.filesDir, "user"), "settings.toml")

    var fillScreen: Boolean = false

    init {
        if (file.isFile) {
            for (line in file.readLines()) {
                val parts = line.split('=', limit = 2)
                if (parts.size == 2 && parts[0].trim() == "fill_screen") fillScreen = parts[1].trim() == "true"
            }
        }
    }

    fun save() {
        file.parentFile?.mkdirs()
        val temp = File(file.path + ".new")
        temp.writeText("fill_screen = $fillScreen\n")
        temp.renameTo(file)
    }
}
