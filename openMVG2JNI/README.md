# Sparse point cloud reconstruction

Call `OpenMVG2JNI.generatePointCloud(folder)` on a worker thread. This example uses a coroutine to process photos in the app’s `scan` directory.

```kotlin
val cloud: File = withContext(Dispatchers.Default) {
    OpenMVG2JNI.generatePointCloud(File(context.filesDir, "scan"))
}
```

Supply a readable, writable directory containing at least two overlapping photos of a stationary scene taken from different positions. Keep the files unchanged until the call returns. Use zero-padded names such as `0001.jpg`, `0002.jpg` to preserve the intended capture order. The scanner sorts regular JPEG and PNG files by filename and ignores subdirectories, symbolic links and other extensions.

The call returns `<folder>/pointcloud.ply`. A successful run atomically replaces the previous output. Invalid directories raise `IllegalArgumentException`. Read, reconstruction and write failures raise `IOException`. The operation is synchronous and a coroutine cancellation does not interrupt native processing.

## Reading a saved cloud

Pass the `File` returned by `generatePointCloud` or reopen the saved file later. The source photos are no longer required.

```kotlin
val vertices: ByteBuffer = withContext(Dispatchers.IO) {
    OpenMVG2JNI.readPointCloud(cloud)
}
val pointCount = vertices.remaining() / OpenMVG2JNI.POINT_STRIDE_BYTES
```

The JVM owns the direct buffer. Its position starts at zero and its limit equals its capacity. It is ready to read without calling `flip()`, and no native release call is needed. The reader validates the exact PLY layout written by this module and raises `IOException` for unreadable files, invalid counts, incompatible headers or mismatched payload lengths.

## File format

The reader skips the ASCII PLY header through the newline after `end_header`. The `element vertex` line gives the number of records. Each 16-byte record contains three little-endian 32-bit floats (XYZ) followed by four unsigned bytes (RGBA, alpha 255). Only reconstructed landmarks are exported. The scene uses relative scale.

## Reconstruction quality

`generatePointCloud(folder)` defaults to `ReconstructionQuality.HIGH`. To select a different preset for a single run, pass it as the second argument.

```kotlin
val cloud = withContext(Dispatchers.Default) {
    OpenMVG2JNI.generatePointCloud(folder, quality = ReconstructionQuality.ULTRA)
}
```

| Quality | Longest side before SIFT | Feature extraction |
| --- | ---: | --- |
| `NORMAL` | 1280 px | Original settings, lowest processing cost |
| `HIGH` (default) | 2048 px | Lower contrast threshold to detect more features |
| `ULTRA` | 2048 px | Same threshold as HIGH, with an extra SIFT octave at double resolution |

ULTRA uses more memory and processing time. Higher sensitivity can increase the number of reconstructed points, depending on image detail and overlap. Regenerate the cloud to change quality. All presets produce the same file and buffer layout.

OpenMVG matches each photo against up to five preceding photos. It estimates the focal length from the 35 mm equivalent in JPEG EXIF when available, falling back to 1.1 times the longest image dimension. Geometric filtering and sequential SfM can discard unmatched views. Little texture or camera rotation without translation may yield no reconstruction.

Decoding is limited to 128 MiB and 64 million pixels per image. The shorter side must remain at least 64 pixels after resizing. Each photo is decoded at its original resolution before feature extraction, so very large photos can still require substantial native memory.
