package com.dv.apps.xyz.openmvg.jni

/** Stable JNI identifiers, independent of enum declaration order. */
enum class ReconstructionQuality(internal val nativeId: Int) {
    /** Standard SIFT, with the longest image side capped at 1280 pixels. */
    NORMAL(0),

    /** More sensitive SIFT at up to 2048 pixels on the longest side. */
    HIGH(1),

    /** Also searches for finer features by doubling the initial SIFT image dimensions. */
    ULTRA(2),
}
