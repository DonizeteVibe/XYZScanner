package com.dv.apps.xyz.openmvg.jni

object OpenMVG2JNI {

    init {
        System.loadLibrary("openmvg2jni")
    }

    external fun stringFromJNI(name: String): String
}