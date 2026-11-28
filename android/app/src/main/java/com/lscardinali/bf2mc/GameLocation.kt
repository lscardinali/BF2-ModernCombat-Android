package com.lscardinali.bf2mc

import android.content.Context
import android.os.Environment
import java.io.File

// Where the game files live: <base>/game. The app's own folder on a removable SD card comes first (getExternalFilesDirs,
// so no storage permission), then internal storage, then the phone's shared storage. The import writes the base it
// chose to <internal>/user/game_dir, which app_main.cpp reads; saves and settings stay in <internal>/user either way.
object GameLocation {
    private const val NEEDED = 4_500_000_000L  // the campaign's files (about 3.7 GB) and room to spare

    // removable SD cards first, then internal storage, then shared storage
    fun candidates(context: Context): List<File> {
        val external = context.getExternalFilesDirs(null).filterNotNull()
        val removable = external.filter {
            runCatching { Environment.isExternalStorageRemovable(it) && Environment.getExternalStorageState(it) == Environment.MEDIA_MOUNTED }
                .getOrDefault(false)
        }
        return (removable + context.filesDir + external).distinct()
    }

    private fun recordFile(context: Context) = File(File(context.filesDir, "user"), "game_dir")

    // the base with an installed game: the one the import recorded, else the first candidate that has one
    fun installed(context: Context): File? {
        val recorded = runCatching { File(recordFile(context).readText().trim()) }.getOrNull()
        if (recorded != null && GameImport.installed(recorded)) return recorded
        return candidates(context).firstOrNull { GameImport.installed(it) }
    }

    // where a new import goes: the first candidate with room for the game, else the roomiest (the import then reports
    // how much space it needs)
    fun importTarget(context: Context): File {
        val all = candidates(context)
        return all.firstOrNull { it.usableSpace >= NEEDED } ?: all.maxBy { it.usableSpace }
    }

    fun record(context: Context, base: File) {
        val f = recordFile(context)
        f.parentFile?.mkdirs()
        f.writeText(base.absolutePath + "\n")
    }
}
