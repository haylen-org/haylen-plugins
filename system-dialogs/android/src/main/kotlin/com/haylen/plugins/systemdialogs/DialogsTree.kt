package com.haylen.plugins.systemdialogs

import android.content.ContentResolver
import android.net.Uri
import android.provider.DocumentsContract
import android.provider.DocumentsContract.Document
import java.io.File
import java.io.IOException

internal class DialogsTree(private val resolver: ContentResolver, private val tree: Uri) {
    private val fields = arrayOf(Document.COLUMN_DOCUMENT_ID, Document.COLUMN_DISPLAY_NAME, Document.COLUMN_MIME_TYPE)
    private val buffer = ByteArray(64 * 1024)
    private var entries = 0
    private var bytes = 0L

    fun copy(into: File): String {
        val id = DocumentsContract.getTreeDocumentId(tree)
        val root = DocumentsContract.buildDocumentUriUsingTree(tree, id)
        val name = resolver.query(root, fields, null, null, null)?.use {
            if (it.moveToFirst()) checkedName(it.getString(1)) else null
        } ?: throw IOException("The selected folder could not be read.")

        val folder = File(into, name)
        if (!folder.mkdirs()) throw IOException("The selected folder could not be created.")
        copyChildren(id, folder, 0)
        return folder.absolutePath
    }

    private fun copyChildren(id: String, folder: File, depth: Int) {
        if (depth >= 64) throw IOException("The selected folder exceeds 64 levels.")
        val uri = DocumentsContract.buildChildDocumentsUriUsingTree(tree, id)
        val children = resolver.query(uri, fields, null, null, null)
            ?: throw IOException("The contents of \"${folder.name}\" could not be listed.")

        children.use {
            while (it.moveToNext()) {
                if (++entries > 10_000) throw IOException("The selected folder exceeds 10,000 entries.")

                val child = it.getString(0)
                val name = checkedName(it.getString(1))
                val destination = File(folder, name)
                if (destination.exists()) throw IOException("The selected folder contains duplicate names.")

                if (it.getString(2) == Document.MIME_TYPE_DIR) {
                    if (!destination.mkdir()) throw IOException("The folder \"$name\" could not be created.")
                    copyChildren(child, destination, depth + 1)
                } else {
                    copyFile(child, destination)
                }
            }
        }
    }

    private fun copyFile(id: String, destination: File) {
        val uri = DocumentsContract.buildDocumentUriUsingTree(tree, id)
        val input = resolver.openInputStream(uri) ?: throw IOException("The document \"${destination.name}\" could not be read.")
        input.use { source ->
            destination.outputStream().use { output ->
                while (true) {
                    val count = source.read(buffer)
                    if (count < 0) break

                    bytes += count
                    if (bytes > 512L * 1024 * 1024) throw IOException("The selected folder exceeds 512 MiB.")

                    output.write(buffer, 0, count)
                }
            }
        }
    }

    private fun checkedName(name: String?): String {
        if (name.isNullOrEmpty() || name == "." || name == ".." || name.any { it == '/' || it == '\\' || it.code < 32 }) {
            throw IOException("The selected folder contains an invalid document name.")
        }
        return name
    }
}
