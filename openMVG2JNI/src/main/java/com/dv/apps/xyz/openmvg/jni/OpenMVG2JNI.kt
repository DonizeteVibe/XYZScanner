package com.dv.apps.xyz.openmvg.jni

import android.os.ParcelFileDescriptor
import androidx.annotation.Keep
import androidx.annotation.WorkerThread
import java.io.File
import java.io.IOException
import java.nio.ByteBuffer
import java.nio.ByteOrder

@Keep
object OpenMVG2JNI {

    const val POINT_STRIDE_BYTES = 16

    init {
        System.loadLibrary("openmvg2jni")
    }

    external fun stringFromJNI(name: String): String

    /**
     * Reconstructs overlapping JPEG/PNG photos in filename order on a worker thread.
     * [quality] controls SIFT sensitivity and resolution for this reconstruction only.
     * Returns a binary little-endian PLY with float XYZ and byte RGBA per point.
     * The app must have read/write access to the folder. Keep the photos unchanged
     * during reconstruction. A failed reconstruction preserves any previous output.
     */
    @WorkerThread
    @JvmOverloads
    @Throws(IOException::class)
    fun generatePointCloud(
        folder: File,
        quality: ReconstructionQuality = ReconstructionQuality.HIGH,
    ): File {
        val directory = folder.canonicalFile
        require(directory.isDirectory) { "Expected a photo directory" }
        ParcelFileDescriptor.open(directory, ParcelFileDescriptor.MODE_READ_ONLY).use {
            nativeGeneratePointCloud(it.fd, quality.nativeId)
        }
        return File(directory, "pointcloud.ply")
    }

    /**
     * Reads a file returned by [generatePointCloud] into a JVM-owned direct buffer.
     * Position is zero. Each record is three little-endian floats followed by RGBA bytes.
     * Throws [IOException] for unreadable files, incompatible layouts or invalid lengths.
     */
    @WorkerThread
    @Throws(IOException::class)
    fun readPointCloud(file: File): ByteBuffer =
        ParcelFileDescriptor.open(file.canonicalFile, ParcelFileDescriptor.MODE_READ_ONLY).use {
            nativeReadPointCloud(it.fd).order(ByteOrder.LITTLE_ENDIAN)
        }

    private external fun nativeGeneratePointCloud(directoryFd: Int, quality: Int)
    private external fun nativeReadPointCloud(fileFd: Int): ByteBuffer
}
