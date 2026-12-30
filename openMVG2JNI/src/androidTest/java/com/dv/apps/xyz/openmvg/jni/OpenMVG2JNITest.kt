package com.dv.apps.xyz.openmvg.jni

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import androidx.test.platform.app.InstrumentationRegistry
import org.junit.After
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.File
import java.io.IOException
import java.nio.ByteOrder
import java.util.UUID
import kotlin.random.Random

class OpenMVG2JNITest {
    private val context = InstrumentationRegistry.getInstrumentation().targetContext
    private val folder = File(context.cacheDir, "photos ${UUID.randomUUID()}").apply { mkdir() }

    @After
    fun cleanup() {
        folder.deleteRecursively()
    }

    @Test
    fun preservesPreviousCloudOnFailure() {
        val output = File(folder, "pointcloud.ply").apply { writeText("original") }
        val error = assertThrows(IOException::class.java) { OpenMVG2JNI.generatePointCloud(folder) }
        assertTrue(error.message!!.contains("at least two"))
        File(folder, "001.jpg").writeText("broken")
        File(folder, "002.jpg").writeText("broken")
        assertThrows(IOException::class.java) { OpenMVG2JNI.generatePointCloud(folder) }
        assertEquals("original", output.readText())
        assertEquals(3, folder.listFiles()!!.size)
    }

    @Test
    fun rejectsImagesWithoutFeatures() {
        val blank = Bitmap.createBitmap(256, 256, Bitmap.Config.ARGB_8888)
        repeat(2) { index ->
            File(folder, "$index.jpeg").outputStream().use {
                assertTrue(blank.compress(Bitmap.CompressFormat.JPEG, 95, it))
            }
        }
        blank.recycle()
        val error = assertThrows(IOException::class.java) { OpenMVG2JNI.generatePointCloud(folder) }
        assertTrue(error.message!!.contains("matches"))
        assertEquals(2, folder.listFiles()!!.size)
    }

    @Test
    fun reconstructsOverlappingViewsWithParallax() {
        // The same textured patches move different distances at different depths.
        val paint = Paint()
        for (frame in 0..2) {
            val bitmap = Bitmap.createBitmap(640, 480, Bitmap.Config.ARGB_8888)
            val canvas = Canvas(bitmap)
            canvas.drawColor(Color.DKGRAY)
            val random = Random(23)
            repeat(60) {
                val x = random.nextInt(90, 600) - frame * random.nextInt(16, 38)
                val y = random.nextInt(35, 440)
                repeat(25) {
                    paint.color = Color.rgb(random.nextInt(256), random.nextInt(256), 120)
                    canvas.drawCircle(
                        x + random.nextInt(-25, 26).toFloat(),
                        y + random.nextInt(-25, 26).toFloat(),
                        random.nextInt(2, 8).toFloat(),
                        paint,
                    )
                }
            }
            val (name, format) = if (frame == 1) {
                "$frame.jpg" to Bitmap.CompressFormat.JPEG
            } else {
                "$frame.PNG" to Bitmap.CompressFormat.PNG
            }
            File(folder, name).outputStream().use {
                assertTrue(bitmap.compress(format, 100, it))
            }
            bitmap.recycle()
        }
        File(folder, "notes.txt").writeText("ignored")
        File(folder, "pointcloud.ply").writeText("previous cloud")
        checkCloud(OpenMVG2JNI.generatePointCloud(folder))
        for (quality in ReconstructionQuality.entries) {
            checkCloud(OpenMVG2JNI.generatePointCloud(folder, quality))
        }
        assertEquals(5, folder.listFiles()!!.size)
    }

    @Test
    fun rejectsMissingMalformedAndTruncatedFiles() {
        val file = File(folder, "pointcloud.ply")
        assertThrows(IOException::class.java) { OpenMVG2JNI.readPointCloud(file) }
        val header = """
            ply
            format binary_little_endian 1.0
            element vertex 1
            property float x
            property float y
            property float z
            property uchar red
            property uchar green
            property uchar blue
            property uchar alpha
            end_header
        """.trimIndent() + "\n"
        fun reject(text: String, payloadBytes: Int = 16) {
            file.writeBytes(text.toByteArray() + ByteArray(payloadBytes))
            assertThrows(IOException::class.java) { OpenMVG2JNI.readPointCloud(file) }
        }
        reject("", 0)
        reject(header.replace("binary_little_endian", "ascii"))
        reject(header.replace("float x", "double x"))
        reject(header.replace("vertex 1", "vertex 0"), 0)
        reject(header.replace("vertex 1", "vertex 134217729"))
        reject(header.replace("vertex 1", "vertex 9999999999999999"))
        reject(header, 15)
        reject(header, 17)
    }

    private fun checkCloud(result: File) {
        assertEquals(File(folder.canonicalFile, "pointcloud.ply"), result)
        val data = result.readBytes()
        val header = data.take(256).toByteArray().toString(Charsets.US_ASCII)
        assertTrue(header.startsWith("ply\nformat binary_little_endian 1.0\n"))
        val count = header.substringAfter("element vertex ").substringBefore('\n').toInt()
        val offset = header.indexOf("end_header\n") + "end_header\n".length
        assertTrue(header.contains("property uchar alpha\nend_header\n"))
        assertTrue(count > 10)
        assertEquals(offset + count * 16, data.size)
        val buffer = OpenMVG2JNI.readPointCloud(result)
        assertTrue(buffer.isDirect)
        assertEquals(ByteOrder.LITTLE_ENDIAN, buffer.order())
        assertEquals(0, buffer.position())
        assertEquals(count * OpenMVG2JNI.POINT_STRIDE_BYTES, buffer.capacity())
        assertEquals(buffer.capacity(), buffer.limit())
        val vertices = ByteArray(buffer.remaining())
        buffer.duplicate().get(vertices)
        assertArrayEquals(data.copyOfRange(offset, data.size), vertices)
        val colors = mutableSetOf<Int>()
        repeat(count) {
            repeat(3) { assertTrue(buffer.float.isFinite()) }
            val color = buffer.int
            assertEquals(255, color ushr 24)
            colors.add(color)
        }
        assertTrue(colors.size > 1)
    }
}
