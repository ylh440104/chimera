package dev.chimera.app

import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

object MachO {
    private const val FAT_MAGIC = 0xcafebabeL
    private const val FAT_MAGIC_64 = 0xcafebabfL
    private const val MH_MAGIC_64 = 0xfeedfacfL
    private const val MH_CIGAM_64 = 0xcffaedfeL
    private const val CPU_TYPE_ARM64 = 0x0100000c
    private const val LC_ENCRYPTION_INFO_64 = 0x2c
    private const val LC_SEGMENT_64 = 0x19

    class Result(val arm64: Boolean, val encrypted: Boolean, val slices: Int)

    fun inspect(file: File): Result {
        val bytes = file.inputStream().use { stream ->
            val buffer = ByteArray(4096)
            var size = 0
            while (size < buffer.size) {
                val n = stream.read(buffer, size, buffer.size - size)
                if (n <= 0) break
                size += n
            }
            buffer.copyOf(size)
        }
        require(bytes.size >= 32) { "可执行文件过小" }
        val buffer = ByteBuffer.wrap(bytes).order(ByteOrder.BIG_ENDIAN)
        val magic = buffer.int.toLong() and 0xffffffffL
        if (magic == FAT_MAGIC || magic == FAT_MAGIC_64) {
            val count = buffer.int
            require(count in 1..64) { "Mach-O 头非法" }
            val stride = if (magic == FAT_MAGIC_64) 32 else 20
            var arm64 = false
            for (index in 0 until count) {
                val base = 8 + index * stride
                if (base + stride > bytes.size) break
                val type = buffer.getInt(base)
                if (type == CPU_TYPE_ARM64) arm64 = true
            }
            return Result(arm64, false, count)
        }
        return inspectThin(bytes)
    }

    private fun inspectThin(bytes: ByteArray): Result {
        val header = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
        val magic = header.int.toLong() and 0xffffffffL
        require(magic == MH_MAGIC_64 || magic == MH_CIGAM_64) { "可执行文件不是 64 位 Mach-O" }
        val type = header.getInt(4)
        val commands = header.getInt(16)
        require(commands in 0..65535) { "Mach-O 加载命令非法" }
        var offset = 32
        var encrypted = false
        repeat(commands) {
            if (offset + 8 > bytes.size) return@repeat
            val command = header.getInt(offset)
            val size = header.getInt(offset + 4)
            if (size < 8 || offset + size > bytes.size) return@repeat
            if (command == LC_ENCRYPTION_INFO_64 && size >= 20) {
                val cryptid = header.getInt(offset + 16)
                if (cryptid != 0) encrypted = true
            }
            offset += size
        }
        return Result(type == CPU_TYPE_ARM64, encrypted, 1)
    }
}