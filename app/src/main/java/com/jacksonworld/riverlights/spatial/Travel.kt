package com.jacksonworld.riverlights.spatial

import android.content.Context
import java.io.File

data class Place(val name: String, val hall: String, val jobs: Int, val sealed: Boolean,
                 val task: String, val hint: String)
data class Journal(val current: Int, val jobs: Int, val seals: Int, val restored: Boolean,
                   val places: List<Place>)

object Travel {
    init { System.loadLibrary("riverlights") }

    // Reads the same atomic save as the game. This process never writes it.
    private external fun read(path: String): Array<String>

    fun load(context: Context): Journal {
        val rows = read(File(context.filesDir, "expedition-v1").absolutePath)
        val meta = rows.first().split('|')
        val places = rows.drop(1).map {
            val fields = it.split('|')
            Place(fields[0], fields[1], fields[2].toInt(), fields[3] == "1", fields[4], fields[5])
        }
        return Journal(meta[0].toInt(), meta[1].toInt(), meta[2].toInt(), meta[3] == "1", places)
    }
}
