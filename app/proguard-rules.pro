# Dragon Fury - regras R8/ProGuard para manter JNI, SDL3, WorkManager e reflexao seguros.

# Todos os metodos nativos e classes que os declaram
-keepclasseswithmembernames,includedescriptorclasses class * {
    native <methods>;
}

# SDL3 Java bridge chamado diretamente por libSDL3.so via JNI
-keep class org.libsdl.app.** { *; }

# Classes JNI do Dragon Fury chamadas por libgame_*.so / libmain.so
-keep class com.dfdx047.dragonfury.game.GameActivity { *; }
-keep class com.dfdx047.dragonfury.game.NativeGameState { *; }
-keep class com.dfdx047.dragonfury.data.GameLib { *; }
-keep class com.dfdx047.dragonfury.data.DisplayRates { *; }
-keep class com.dfdx047.dragonfury.data.GameAssets { *; }
-keep class com.dfdx047.dragonfury.data.NativeLibs { *; }
-keep class com.dfdx047.dragonfury.data.TurnipCompat { *; }
-keep class com.dfdx047.dragonfury.drivers.DriverRepository { *; }

# WorkManager workers instanciados via reflexao
-keep class com.dfdx047.dragonfury.update.UpdateWorker { *; }

# Enums usados em serializacao/keys
-keepclassmembers enum * {
    public static **[] values();
    public static ** valueOf(java.lang.String);
}

# Manter atributos essenciais para Compose / Coroutines
-keepattributes SourceFile,LineNumberTable
-dontwarn kotlin.jvm.functions.**
