// Based on Blackline Interactive implementation
#include "runtime/ps2_memory.h"
#include "runtime/ps2_profile.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

enum VIFCmd : uint8_t
{
    VIF_NOP = 0x00,
    VIF_STCYCL = 0x01,
    VIF_OFFSET = 0x02,
    VIF_BASE = 0x03,
    VIF_ITOP = 0x04,
    VIF_STMOD = 0x05,
    VIF_MSKPATH3 = 0x06,
    VIF_MARK = 0x07,
    VIF_FLUSHE = 0x10,
    VIF_FLUSH = 0x11,
    VIF_FLUSHA = 0x13,
    VIF_MSCAL = 0x14,
    VIF_MSCALF = 0x15,
    VIF_MSCNT = 0x17,
    VIF_STMASK = 0x20,
    VIF_STROW = 0x30,
    VIF_STCOL = 0x31,
    VIF_MPG = 0x4A,
    VIF_DIRECT = 0x50,
    VIF_DIRECTHL = 0x51,
};

namespace
{
    constexpr uint8_t kGifFmtImage = 2u;

    struct VifUnpackProfile
    {
        struct Sample
        {
            uint64_t count = 0;
            uint64_t bytes = 0;
            uint64_t totalNs = 0;
            uint64_t maxNs = 0;
        };

        static constexpr size_t kSlots = 128u * 4u * 256u;
        std::array<Sample, kSlots> samples{};
        bool enabled = std::getenv("DISNEY_VIF_PROFILE") != nullptr;

        static VifUnpackProfile &instance()
        {
            static VifUnpackProfile profile;
            return profile;
        }

        void record(uint8_t opcode, uint8_t mode, uint8_t num, uint32_t bytes, uint64_t ns)
        {
            const size_t index = (static_cast<size_t>(opcode) * 4u + mode) * 256u + num;
            Sample &sample = samples[index];
            ++sample.count;
            sample.bytes += bytes;
            sample.totalNs += ns;
            if (ns > sample.maxNs)
                sample.maxNs = ns;
        }

        void writeCsv()
        {
            if (!enabled)
                return;
            if (FILE *file = std::fopen("analysis/vif-unpack-profile.csv", "wb"))
            {
                std::fputs("opcode,vl,vn,stmod,num,vector_count,bytes,count,total_us,max_us\n", file);
                for (uint32_t opcode = 0; opcode < 128u; ++opcode)
                {
                    if ((opcode & 0x60u) != 0x60u)
                        continue;
                    const uint32_t vl = opcode & 3u;
                    const uint32_t vn = (opcode >> 2) & 3u;
                    for (uint32_t mode = 0; mode < 4u; ++mode)
                    {
                        for (uint32_t num = 0; num < 256u; ++num)
                        {
                            const Sample &sample = samples[(opcode * 4u + mode) * 256u + num];
                            if (!sample.count)
                                continue;
                            const uint32_t vectors = num ? num : 256u;
                            std::fprintf(file, "0x%02x,%u,%u,%u,%u,%u,%llu,%llu,%.3f,%.3f\n",
                                         opcode, vl, vn, mode, num, vectors,
                                         static_cast<unsigned long long>(sample.bytes),
                                         static_cast<unsigned long long>(sample.count),
                                         sample.totalNs / 1000.0, sample.maxNs / 1000.0);
                        }
                    }
                }
                std::fclose(file);
            }
        }

        ~VifUnpackProfile()
        {
            writeCsv();
        }
    };

    struct VifUnpackTimer
    {
        VifUnpackProfile *profile = nullptr;
        uint8_t opcode = 0;
        uint8_t mode = 0;
        uint8_t num = 0;
        uint32_t bytes = 0;
        std::chrono::steady_clock::time_point start{};

        VifUnpackTimer(uint8_t op, uint8_t stmod, uint8_t vectorCount)
            : opcode(op), mode(stmod), num(vectorCount)
        {
            auto &candidate = VifUnpackProfile::instance();
            if (candidate.enabled)
            {
                profile = &candidate;
                start = std::chrono::steady_clock::now();
            }
        }

        ~VifUnpackTimer()
        {
            if (profile)
            {
                const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - start).count();
                profile->record(opcode, mode, num, bytes, static_cast<uint64_t>(elapsed));
            }
        }
    };

    uint32_t pendingGifImageQwc(const uint8_t *data, uint32_t sizeBytes)
    {
        if (!data || sizeBytes < 16u)
            return 0u;

        uint32_t offset = 0u;
        while (offset + 16u <= sizeBytes)
        {
            uint64_t tagLo = 0u;
            std::memcpy(&tagLo, data + offset, sizeof(tagLo));
            offset += 16u;

            const uint32_t nloop = static_cast<uint32_t>(tagLo & 0x7FFFu);
            const uint8_t flg = static_cast<uint8_t>((tagLo >> 58) & 0x3u);
            uint32_t nreg = static_cast<uint32_t>((tagLo >> 60) & 0xFu);
            if (nreg == 0u)
                nreg = 16u;

            uint64_t payloadBytes = 0u;
            if (flg == 0u) // PACKED
            {
                payloadBytes = static_cast<uint64_t>(nloop) * nreg * 16ull;
            }
            else if (flg == 1u) // REGLIST, padded to a quadword
            {
                payloadBytes = static_cast<uint64_t>(nloop) * nreg * 8ull;
                payloadBytes = (payloadBytes + 15ull) & ~15ull;
            }
            else if (flg == kGifFmtImage || flg == 3u) // FLG=3 ("disabled" in the GS manual) behaves exactly like IMAGE: NLOOP qwords of image data.
            {
                payloadBytes = static_cast<uint64_t>(nloop) * 16ull;
                const uint64_t availableBytes = sizeBytes - offset;
                if (payloadBytes > availableBytes)
                {
                    return static_cast<uint32_t>((payloadBytes - availableBytes) / 16ull);
                }
            }
            else
            {
                return 0u;
            }

            if (payloadBytes > static_cast<uint64_t>(sizeBytes - offset))
                return 0u;
            offset += static_cast<uint32_t>(payloadBytes);
        }

        return 0u;
    }

    // MPG writes 8-byte micro-instructions in a ring: an upload aimed near the top of VU
    // code memory continues at address 0, it does not stop there.
    void uploadMicroMemory(uint8_t *micro, uint32_t microSize, uint32_t address,
                           const uint8_t *data, uint32_t size)
    {
        const uint32_t firstSize = std::min(size, microSize - address);
        std::memcpy(micro + address, data, firstSize);
        if (firstSize < size)
        {
            std::memcpy(micro, data + firstSize, size - firstSize);
            Ps2Profile::mpgWrapped.fetch_add(1, std::memory_order_relaxed);
        }
    }
}

void ps2WriteVifUnpackProfile()
{
    VifUnpackProfile::instance().writeCsv();
}

namespace
{
    std::atomic<uint32_t> vif0DropCount{0u};
    std::atomic<uint32_t> vif0UnknownCount{0u};

    // Unmasked UNPACK with every source vector available (cl >= wl): writes wl vectors and then
    // skips cl - wl. STMOD 0 writes raw fields; with `row` (STMOD 1, four components) each field is
    // offset by the row register. It avoids the per-vector modulo/divide and the read-modify-write
    // of the general path. The game's vertex uploads are the skipping shape (cl > wl).
    // dataSize is the target VU memory size: VU1 has 16KB (1024 vectors) but VU0
    // only has 4KB (256 vectors), so the vector index must wrap on the size.
    bool unpackSequential(uint8_t *vuData, const uint8_t *srcBase, uint32_t count,
                          uint32_t bytesPerVector, uint32_t vuAddr, uint32_t vl, uint32_t vn,
                          bool zeroExtend, uint32_t dataSize, uint32_t cl = 1u, uint32_t wl = 1u,
                          const uint32_t *row = nullptr)
    {
        if (vl == 3u && vn != 3u)
            return false; // not a wrapped/valid packed format: general path handles it

        const uint32_t vecMask = (dataSize / 16u) - 1u;
        const uint32_t components = vn + 1u;
        auto ext16 = [zeroExtend](uint16_t raw) -> uint32_t
        { return zeroExtend ? static_cast<uint32_t>(raw)
                            : static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(raw))); };
        auto ext8 = [zeroExtend](uint8_t raw) -> uint32_t
        { return zeroExtend ? static_cast<uint32_t>(raw)
                            : static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(raw))); };

        uint32_t destVec = vuAddr & vecMask;
        const uint8_t *src = srcBase;
        const uint32_t skip = cl - wl;
        uint32_t cycle = 0u;

        for (uint32_t i = 0; i < count; ++i)
        {
            uint8_t *dst = vuData + destVec * 16u;
            if (destVec * 16u + 16u <= dataSize)
            {
                if (vl == 0u)
                {
                    if (components == 4u)
                    {
                        std::memcpy(dst, src, 16u);
                    }
                    else if (components == 3u)
                    {
                        std::memcpy(dst, src, 12u);
                    }
                    else if (components == 2u)
                    {
                        std::memcpy(dst, src, 8u);
                    }
                    else
                    {
                        uint32_t scalar = 0u;
                        std::memcpy(&scalar, src, sizeof(scalar));
                        std::memcpy(dst, &scalar, 4u);
                        std::memcpy(dst + 4, &scalar, 4u);
                        std::memcpy(dst + 8, &scalar, 4u);
                        std::memcpy(dst + 12, &scalar, 4u);
                    }
                }
                else if (vl == 1u)
                {
                    uint32_t lanes[4] = {0u, 0u, 0u, 0u};
                    if (components == 1u)
                    {
                        uint16_t raw = 0u;
                        std::memcpy(&raw, src, sizeof(raw));
                        lanes[0] = lanes[1] = lanes[2] = lanes[3] = ext16(raw);
                    }
                    else
                    {
                        for (uint32_t c = 0u; c < components; ++c)
                        {
                            uint16_t raw = 0u;
                            std::memcpy(&raw, src + c * 2u, sizeof(raw));
                            lanes[c] = ext16(raw);
                        }
                    }
                    std::memcpy(dst, lanes, components == 1u ? 16u : components * 4u);
                }
                else if (vl == 2u)
                {
                    uint32_t lanes[4] = {0u, 0u, 0u, 0u};
                    if (components == 1u)
                    {
                        lanes[0] = lanes[1] = lanes[2] = lanes[3] = ext8(src[0]);
                    }
                    else
                    {
                        for (uint32_t c = 0u; c < components; ++c)
                            lanes[c] = ext8(src[c]);
                    }
                    std::memcpy(dst, lanes, components == 1u ? 16u : components * 4u);
                }
                else
                {
                    uint16_t packed = 0u;
                    std::memcpy(&packed, src, sizeof(packed));
                    uint32_t lanes[4];
                    lanes[0] = packed & 0x1Fu;
                    lanes[1] = (packed >> 5) & 0x1Fu;
                    lanes[2] = (packed >> 10) & 0x1Fu;
                    lanes[3] = (packed >> 15) & 0x01u;
                    std::memcpy(dst, lanes, 16u);
                }
            }

            if (row && destVec * 16u + 16u <= dataSize)
            {
                uint32_t lanes[4];
                std::memcpy(lanes, dst, 16u);
                for (uint32_t c = 0u; c < 4u; ++c)
                    lanes[c] += row[c];
                std::memcpy(dst, lanes, 16u);
            }

            uint32_t step = 1u;
            if (++cycle == wl)
            {
                cycle = 0u;
                step += skip;
            }
            destVec = (destVec + step) & vecMask;
            src += bytesPerVector;
        }

        return true;
    }

    struct UnpackSpec
    {
        uint8_t *vuData = nullptr;
        uint32_t dataSize = 0u;
        const uint8_t *srcBase = nullptr;
        uint32_t writeVectorCount = 0u;
        uint32_t sourceVectorCount = 0u;
        uint32_t bytesPerVector = 0u;
        uint32_t vuAddr = 0u;
        uint32_t cl = 1u;
        uint32_t wl = 1u;
        uint32_t vl = 0u;
        uint32_t vn = 0u;
        int components = 1;
        bool maskEnable = false;
        bool zeroExtend = false;
        VIFRegisters *regs = nullptr;
    };

    // General UNPACK: covers the cl/wl write-cycle shapes, MASK and the STMOD
    // row/column sources that the sequential fast path cannot handle. Both VIF
    // units share it because VIF0 drives VU0 and VIF1 drives VU1 with the same
    // command encoding; only the destination size differs (4KB versus 16KB).
    void unpackGeneral(const UnpackSpec &spec)
    {
        VIFRegisters &regs = *spec.regs;
        const uint32_t vecMask = (spec.dataSize / 16u) - 1u;
        const uint32_t components = static_cast<uint32_t>(spec.components);

        auto extend16 = [&](uint16_t raw) -> uint32_t
        {
            if (spec.zeroExtend)
                return static_cast<uint32_t>(raw);
            return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(raw)));
        };

        auto extend8 = [&](uint8_t raw) -> uint32_t
        {
            if (spec.zeroExtend)
                return static_cast<uint32_t>(raw);
            return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(raw)));
        };

        uint32_t srcIndex = 0u;
        for (uint32_t writeIndex = 0; writeIndex < spec.writeVectorCount; ++writeIndex)
        {
            const uint32_t cyclePos = writeIndex % spec.wl;
            const bool sourceAvailable = (spec.cl >= spec.wl) || (cyclePos < spec.cl);

            uint32_t destVec = 0;
            if (spec.cl >= spec.wl)
            {
                destVec = (spec.vuAddr + (writeIndex / spec.wl) * spec.cl + cyclePos) & vecMask;
            }
            else
            {
                destVec = (spec.vuAddr + writeIndex) & vecMask;
            }

            uint32_t destOff = destVec * 16u;
            if (destOff + 16u > spec.dataSize)
            {
                if (sourceAvailable && srcIndex < spec.sourceVectorCount)
                    ++srcIndex;
                continue;
            }

            uint32_t lanes[4] = {0u, 0u, 0u, 0u};
            std::memcpy(lanes, spec.vuData + destOff, sizeof(lanes));
            uint32_t decompressed[4] = {lanes[0], lanes[1], lanes[2], lanes[3]};
            bool decoded = false;

            const uint8_t *srcVec = nullptr;
            if (sourceAvailable && srcIndex < spec.sourceVectorCount)
            {
                srcVec = spec.srcBase + srcIndex * spec.bytesPerVector;
                ++srcIndex;
                decoded = true;
            }

            bool handledFormat = true;
            if (!decoded)
            {
                handledFormat = false;
            }
            else if (spec.vl == 0u)
            {
                if (components == 1u)
                {
                    uint32_t scalar = 0;
                    std::memcpy(&scalar, srcVec, sizeof(scalar));
                    decompressed[0] = scalar;
                    decompressed[1] = scalar;
                    decompressed[2] = scalar;
                    decompressed[3] = scalar;
                }
                else
                {
                    const uint32_t limit = (components > 4u) ? 4u : components;
                    for (uint32_t c = 0; c < limit; ++c)
                    {
                        uint32_t scalar = 0;
                        std::memcpy(&scalar, srcVec + c * 4u, sizeof(scalar));
                        decompressed[c] = scalar;
                    }
                }
            }
            else if (spec.vl == 1u)
            {
                if (components == 1u)
                {
                    uint16_t raw = 0;
                    std::memcpy(&raw, srcVec, sizeof(raw));
                    const uint32_t scalar = extend16(raw);
                    decompressed[0] = scalar;
                    decompressed[1] = scalar;
                    decompressed[2] = scalar;
                    decompressed[3] = scalar;
                }
                else
                {
                    const uint32_t limit = (components > 4u) ? 4u : components;
                    for (uint32_t c = 0; c < limit; ++c)
                    {
                        uint16_t raw = 0;
                        std::memcpy(&raw, srcVec + c * 2u, sizeof(raw));
                        decompressed[c] = extend16(raw);
                    }
                }
            }
            else if (spec.vl == 2u)
            {
                if (components == 1u)
                {
                    const uint32_t scalar = extend8(srcVec[0]);
                    decompressed[0] = scalar;
                    decompressed[1] = scalar;
                    decompressed[2] = scalar;
                    decompressed[3] = scalar;
                }
                else
                {
                    const uint32_t limit = (components > 4u) ? 4u : components;
                    for (uint32_t c = 0; c < limit; ++c)
                    {
                        decompressed[c] = extend8(srcVec[c]);
                    }
                }
            }
            else if (spec.vl == 3u && spec.vn == 3u)
            {
                // V4-5: packed color-like format in a single 16-bit value.
                uint16_t packed = 0;
                std::memcpy(&packed, srcVec, sizeof(packed));
                decompressed[0] = packed & 0x1Fu;
                decompressed[1] = (packed >> 5) & 0x1Fu;
                decompressed[2] = (packed >> 10) & 0x1Fu;
                decompressed[3] = (packed >> 15) & 0x01u;
            }
            else
            {
                handledFormat = false;
            }

            // Unknown compressed format fallback: preserve legacy raw-copy behavior.
            if (!handledFormat && decoded && !spec.maskEnable && (regs.mode == 0u || regs.mode == 3u))
            {
                uint32_t copyBytes = (spec.bytesPerVector < 16u) ? spec.bytesPerVector : 16u;
                std::memcpy(spec.vuData + destOff, srcVec, copyBytes);
                continue;
            }

            const bool canAdd = (spec.vl != 3u || spec.vn != 3u);
            const uint32_t mode = regs.mode & 3u;
            const uint32_t colIdx = (cyclePos > 3u) ? 3u : cyclePos;
            const uint32_t maskCycle = (cyclePos > 3u) ? 3u : cyclePos;

            for (uint32_t field = 0u; field < 4u; ++field)
            {
                uint32_t maskSpec = 0u;
                if (spec.maskEnable)
                {
                    const uint32_t shift = ((maskCycle * 4u) + field) * 2u;
                    maskSpec = (regs.mask >> shift) & 0x3u;
                }

                // In fill-write cycles with suspended source reads, treat raw-data selections as row-fill.
                if (!decoded && maskSpec == 0u)
                    maskSpec = 1u;

                uint32_t writeVal = lanes[field];
                if (maskSpec == 0u)
                {
                    if (handledFormat)
                    {
                        writeVal = decompressed[field];
                        if (canAdd && (mode == 1u || mode == 2u))
                        {
                            writeVal = writeVal + regs.row[field];
                            if (mode == 2u)
                                regs.row[field] = writeVal;
                        }
                    }
                }
                else if (maskSpec == 1u)
                {
                    writeVal = regs.row[field];
                }
                else if (maskSpec == 2u)
                {
                    writeVal = regs.col[colIdx];
                }
                else
                {
                    continue; // write-protect
                }

                lanes[field] = writeVal;
            }

            std::memcpy(spec.vuData + destOff, lanes, sizeof(lanes));
        }
    }
}

void PS2Memory::processVIF0Data(uint32_t srcPhys, uint32_t sizeBytes)
{
    if (sizeBytes == 0u || srcPhys >= PS2_RAM_SIZE)
        return;

    const uint64_t requestedEnd = static_cast<uint64_t>(srcPhys) + static_cast<uint64_t>(sizeBytes);
    if (requestedEnd > static_cast<uint64_t>(PS2_RAM_SIZE))
        sizeBytes = PS2_RAM_SIZE - srcPhys;

    processVIF0Data(m_rdram + srcPhys, sizeBytes);
}

void PS2Memory::processVIF0Data(const uint8_t *data, uint32_t sizeBytes)
{
    if (sizeBytes == 0u)
        return;

    uint32_t pos = 0;
    while (pos + 4 <= sizeBytes)
    {
        uint32_t cmd = 0u;
        std::memcpy(&cmd, data + pos, sizeof(cmd));
        pos += 4u;

        const uint8_t opcode = static_cast<uint8_t>((cmd >> 24) & 0x7Fu);
        const uint16_t imm = static_cast<uint16_t>(cmd & 0xFFFFu);
        const uint8_t num = static_cast<uint8_t>((cmd >> 16) & 0xFFu);
        const bool irq = (cmd & 0x80000000u) != 0u;

        vif0_regs.code = cmd;
        vif0_regs.num = num;
        if (irq)
            vif0_regs.stat |= (1u << 11);

        if (opcode == VIF_NOP)
        {
            continue;
        }
        else if (opcode == VIF_STCYCL)
        {
            vif0_regs.cycle = imm;
            continue;
        }
        else if (opcode == VIF_OFFSET)
        {
            // OFFSET is the top-pointer reset used before each VU0 upload batch: it loads
            // TOPS from BASE, and UNPACK with the TOPS-offset bit reads vif0_regs.tops.
            vif0_regs.ofst = imm & 0x3FFu;
            vif0_regs.tops = vif0_regs.base & 0x3FFu;
            continue;
        }
        else if (opcode == VIF_BASE)
        {
            vif0_regs.base = imm & 0x3FFu;
            continue;
        }
        else if (opcode == VIF_ITOP)
        {
            vif0_regs.itops = imm & 0x3FFu;
            continue;
        }
        else if (opcode == VIF_STMOD)
        {
            vif0_regs.mode = imm & 3u;
            continue;
        }
        else if (opcode == VIF_MARK)
        {
            vif0_regs.mark = imm;
            vif0_regs.stat |= (1u << 6);
            continue;
        }
        else if (opcode == VIF_FLUSHE || opcode == VIF_FLUSH || opcode == VIF_FLUSHA)
        {
            continue;
        }
        else if (opcode == VIF_STMASK)
        {
            if (pos + 4u > sizeBytes)
                break;
            std::memcpy(&vif0_regs.mask, data + pos, sizeof(vif0_regs.mask));
            pos += 4u;
            continue;
        }
        else if (opcode == VIF_STROW)
        {
            if (pos + 16u > sizeBytes)
                break;
            std::memcpy(vif0_regs.row, data + pos, 16u);
            pos += 16u;
            continue;
        }
        else if (opcode == VIF_STCOL)
        {
            if (pos + 16u > sizeBytes)
                break;
            std::memcpy(vif0_regs.col, data + pos, 16u);
            pos += 16u;
            continue;
        }
        else if (opcode == VIF_MPG)
        {
            const uint32_t destAddr =
                (static_cast<uint32_t>(imm & 0x1FFu) * 8u) & (PS2_VU0_CODE_SIZE - 1u);
            const uint32_t instructionCount = (num == 0u) ? 256u : static_cast<uint32_t>(num);
            const uint32_t mpgBytes = instructionCount * 8u;
            if (m_vu0Code && mpgBytes > 0u && pos < sizeBytes)
            {
                const uint32_t available = sizeBytes - pos;
                const uint32_t copyBytes = (available < mpgBytes) ? available : mpgBytes;
                uploadMicroMemory(m_vu0Code, PS2_VU0_CODE_SIZE, destAddr, data + pos, copyBytes);
                markVU0CodeModified();
            }

            pos += mpgBytes;
            if (pos > sizeBytes)
                break;
            continue;
        }
        else if ((opcode & 0x60u) == 0x60u)
        {
            const uint8_t vn = static_cast<uint8_t>((opcode >> 2) & 0x3u);
            const uint8_t vl = static_cast<uint8_t>(opcode & 0x3u);
            const int components = static_cast<int>(vn) + 1;
            int bitsPerComponent = 32;
            switch (vl)
            {
            case 0:
                bitsPerComponent = 32;
                break;
            case 1:
                bitsPerComponent = 16;
                break;
            case 2:
                bitsPerComponent = 8;
                break;
            case 3:
                bitsPerComponent = (vn == 3u) ? 4 : 16;
                break;
            default:
                break;
            }
            const int bitsPerVector = (vl == 3u && vn == 3u) ? 16 : (components * bitsPerComponent);
            uint32_t bytesPerVector = static_cast<uint32_t>((bitsPerVector + 7) / 8);
            const uint32_t writeVectorCount = (num == 0u) ? 256u : static_cast<uint32_t>(num);
            uint32_t cl = vif0_regs.cycle & 0xFFu;
            uint32_t wl = (vif0_regs.cycle >> 8) & 0xFFu;
            if (cl == 0u)
                cl = 1u;
            if (wl == 0u)
                wl = 1u;
            uint32_t sourceVectorCount = writeVectorCount;
            if (cl < wl)
            {
                const uint32_t fullBlocks = writeVectorCount / wl;
                uint32_t remainder = writeVectorCount % wl;
                if (remainder > cl)
                    remainder = cl;
                sourceVectorCount = fullBlocks * cl + remainder;
            }
            uint32_t totalBytes = sourceVectorCount * bytesPerVector;
            totalBytes = (totalBytes + 3u) & ~3u;

            const bool maskEnable = (opcode & 0x10u) != 0u;
            const bool zeroExtend = (imm & 0x4000u) != 0u;

            if (m_vu0Data && totalBytes > 0u && pos + totalBytes <= sizeBytes)
            {
                uint32_t vuAddr = static_cast<uint32_t>(imm & 0x3FFu);
                if ((imm & 0x8000u) != 0u)
                    vuAddr = (vuAddr + (vif0_regs.tops & 0x3FFu)) & 0x3FFu;
                const uint8_t *srcBase = data + pos;
                if (cl == wl && !maskEnable && (vif0_regs.mode & 3u) == 0u &&
                    unpackSequential(m_vu0Data, srcBase, writeVectorCount, bytesPerVector, vuAddr,
                                     static_cast<uint32_t>(vl), static_cast<uint32_t>(vn), zeroExtend,
                                     PS2_VU0_DATA_SIZE))
                {
                    pos += totalBytes;
                    if (pos > sizeBytes)
                        break;
                    continue;
                }
                UnpackSpec spec;
                spec.vuData = m_vu0Data;
                spec.dataSize = PS2_VU0_DATA_SIZE;
                spec.srcBase = srcBase;
                spec.writeVectorCount = writeVectorCount;
                spec.sourceVectorCount = sourceVectorCount;
                spec.bytesPerVector = bytesPerVector;
                spec.vuAddr = vuAddr;
                spec.cl = cl;
                spec.wl = wl;
                spec.vl = vl;
                spec.vn = vn;
                spec.components = components;
                spec.maskEnable = maskEnable;
                spec.zeroExtend = zeroExtend;
                spec.regs = &vif0_regs;
                unpackGeneral(spec);
            }
            else if (totalBytes > 0u)
            {
                // A dropped UNPACK leaves VU0 without the vectors the microprogram
                // reads back, so it has to be counted instead of failing silently.
                const uint32_t drops =
                    vif0DropCount.fetch_add(1u, std::memory_order_relaxed) + 1u;
                if (drops <= 16u || (drops & 0x3FFu) == 0u)
                {
                    std::fprintf(stderr,
                                 "[vif0] unpack dropped opcode=0x%02x num=%u bytes=%u pos=%u size=%u total=%u\n",
                                 static_cast<unsigned>(opcode), static_cast<unsigned>(num),
                                 bytesPerVector, pos, sizeBytes, totalBytes);
                }
            }
            pos += totalBytes;
            if (pos > sizeBytes)
                break;
            continue;
        }
        else
        {
            // Unknown or unmodelled VIF0 command: the payload length is not known, so the
            // packet cannot be resynced and the walk stops here. Counting it is what tells a
            // run apart from a hang: without a number this branch is indistinguishable from
            // a packet that was never sent.
            const uint32_t hits =
                vif0UnknownCount.fetch_add(1u, std::memory_order_relaxed) + 1u;
            if (hits <= 16u || (hits & 0x3FFu) == 0u)
            {
                std::fprintf(stderr,
                             "[vif0] unhandled opcode=0x%02x cmd=0x%08x pos=%u size=%u total=%u\n",
                             static_cast<unsigned>(opcode), cmd, pos, sizeBytes, hits);
            }
            break;
        }
    }
}

void PS2Memory::processVIF1Data(uint32_t srcPhys, uint32_t sizeBytes)
{
    if (sizeBytes == 0u || srcPhys >= PS2_RAM_SIZE)
        return;

    const uint64_t requestedEnd = static_cast<uint64_t>(srcPhys) + static_cast<uint64_t>(sizeBytes);
    if (requestedEnd > static_cast<uint64_t>(PS2_RAM_SIZE))
        sizeBytes = PS2_RAM_SIZE - srcPhys;

    processVIF1Data(m_rdram + srcPhys, sizeBytes);
}

void PS2Memory::processVIF1Data(const uint8_t *data, uint32_t sizeBytes)
{
    Ps2Profile::Timer<decltype(Ps2Profile::vif1Ns)> vif1Timer(Ps2Profile::vif1Ns);
    if (sizeBytes == 0u)
        return;

    uint32_t pos = 0;

    while (pos + 4 <= sizeBytes)
    {
        if (m_vif1PendingPath2ImageQwc != 0u)
        {
            const uint32_t availableQw = (sizeBytes - pos) / 16u;
            if (availableQw == 0u)
            {
                break;
            }

            const uint32_t chunkQw = std::min<uint32_t>(m_vif1PendingPath2ImageQwc, availableQw);
            m_vif1ImagePacketScratch.resize(16u + static_cast<size_t>(chunkQw) * 16u);
            uint8_t *imagePacket = m_vif1ImagePacketScratch.data();
            const uint64_t imageTag =
                static_cast<uint64_t>(chunkQw & 0x7FFFu) |
                ((m_vif1PendingPath2ImageQwc == chunkQw) ? (1ull << 15) : 0ull) |
                (static_cast<uint64_t>(kGifFmtImage) << 58);
            std::memcpy(imagePacket, &imageTag, sizeof(imageTag));
            std::memcpy(imagePacket + 16u, data + pos, static_cast<size_t>(chunkQw) * 16u);
            submitGifPacket(GifPathId::Path2, imagePacket, static_cast<uint32_t>(m_vif1ImagePacketScratch.size()), true, m_vif1PendingPath2DirectHl);

            pos += chunkQw * 16u;
            m_vif1PendingPath2ImageQwc -= chunkQw;
            if (m_vif1PendingPath2ImageQwc == 0u)
            {
                m_vif1PendingPath2DirectHl = false;
            }
            continue;
        }

        uint32_t cmd;
        memcpy(&cmd, data + pos, 4);
        pos += 4;

        uint8_t opcode = (cmd >> 24) & 0x7F;
        uint16_t imm = cmd & 0xFFFF;
        uint8_t num = (cmd >> 16) & 0xFF;
        const bool irq = (cmd & 0x80000000u) != 0u;

        // Track most-recent command for VIFn_CODE emulation.
        vif1_regs.code = cmd;
        vif1_regs.num = num;
        if (irq)
            vif1_regs.stat |= (1u << 11); // INT

        if (opcode == VIF_NOP)
        {
            continue;
        }
        else if (opcode == VIF_STCYCL)
        {
            vif1_regs.cycle = imm;
            continue;
        }
        else if (opcode == VIF_OFFSET)
        {
            // VIF double-buffer setup. OFFSET clears DBF and resets TOPS to BASE.
            // Do not rewrite BASE from the previous TOPS value.
            vif1_regs.ofst = imm & 0x3FFu;
            vif1_regs.tops = vif1_regs.base & 0x3FFu;
            vif1_regs.stat &= ~(1u << 7); // clear DBF
            continue;
        }
        else if (opcode == VIF_BASE)
        {
            // BASE only updates the base register. TOPS changes on OFFSET/MSCAL.
            vif1_regs.base = imm & 0x3FFu;
            continue;
        }
        else if (opcode == VIF_ITOP)
        {
            // ITOP VIFcode writes pending ITOPS; VU XITOP observes it after MSCAL/MSCNT.
            vif1_regs.itops = imm & 0x3FFu;
            continue;
        }
        else if (opcode == VIF_STMOD)
        {
            vif1_regs.mode = imm & 3u;
            continue;
        }
        else if (opcode == VIF_MSKPATH3)
        {
            // VIF command docs: MSKPATH3 uses IMMEDIATE bit 15.
            const bool wasMasked = m_path3Masked;
            m_path3Masked = (imm & 0x8000u) != 0u;
            if (wasMasked && !m_path3Masked)
                flushMaskedPath3Packets();
            continue;
        }
        else if (opcode == VIF_MARK)
        {
            vif1_regs.mark = imm;
            vif1_regs.stat |= (1u << 6); // MRK
            continue;
        }
        else if (opcode == VIF_FLUSHE || opcode == VIF_FLUSH || opcode == VIF_FLUSHA)
        {
            continue;
        }
        else if (opcode == VIF_MSCAL || opcode == VIF_MSCALF)
        {
            uint32_t startPC = (uint32_t)imm * 8u;

            const uint32_t runTop = vif1_regs.tops & 0x3FFu;
            const uint32_t runItop = vif1_regs.itops & 0x3FFu;
            vif1_regs.top = runTop;
            vif1_regs.itop = runItop;

            const bool dbf = (vif1_regs.stat & (1u << 7)) != 0u;
            if (dbf)
                vif1_regs.tops = vif1_regs.base & 0x3FFu;
            else
                vif1_regs.tops = (vif1_regs.base + vif1_regs.ofst) & 0x3FFu;
            vif1_regs.stat ^= (1u << 7); // toggle DBF

            if (m_vu1MscalCallback)
                m_vu1MscalCallback(startPC, runTop, runItop);
            continue;
        }
        else if (opcode == VIF_MSCNT)
        {
            const uint32_t runTop = vif1_regs.tops & 0x3FFu;
            const uint32_t runItop = vif1_regs.itops & 0x3FFu;
            vif1_regs.top = runTop;
            vif1_regs.itop = runItop;

            const bool dbf = (vif1_regs.stat & (1u << 7)) != 0u;
            if (dbf)
                vif1_regs.tops = vif1_regs.base & 0x3FFu;
            else
                vif1_regs.tops = (vif1_regs.base + vif1_regs.ofst) & 0x3FFu;
            vif1_regs.stat ^= (1u << 7); // toggle DBF

            if (m_vu1MscntCallback)
                m_vu1MscntCallback(runTop, runItop);
            continue;
        }
        else if (opcode == VIF_STMASK)
        {
            if (pos + 4 > sizeBytes)
                break;
            uint32_t maskValue = 0;
            std::memcpy(&maskValue, data + pos, sizeof(maskValue));
            vif1_regs.mask = maskValue;
            pos += 4;
            continue;
        }
        else if (opcode == VIF_STROW)
        {
            if (pos + 16 > sizeBytes)
                break;
            std::memcpy(vif1_regs.row, data + pos, 16);
            pos += 16;
            continue;
        }
        else if (opcode == VIF_STCOL)
        {
            if (pos + 16 > sizeBytes)
                break;
            std::memcpy(vif1_regs.col, data + pos, 16);
            pos += 16;
            continue;
        }
        else if (opcode == VIF_MPG)
        {
            const uint32_t destAddr =
                (static_cast<uint32_t>(imm) * 8u) & (PS2_VU1_CODE_SIZE - 1u);
            const uint32_t instructionCount = (num == 0u) ? 256u : static_cast<uint32_t>(num);
            const uint32_t mpgBytes = instructionCount * 8u;
            if (m_vu1Code && mpgBytes > 0 && pos < sizeBytes)
            {
                const uint32_t available = sizeBytes - pos;
                const uint32_t copyBytes = (available < mpgBytes) ? available : mpgBytes;
                uploadMicroMemory(m_vu1Code, PS2_VU1_CODE_SIZE, destAddr, data + pos, copyBytes);
                markVU1CodeModified();
            }
            pos += mpgBytes;
            if (pos > sizeBytes)
                break;
            continue;
        }
        else if (opcode == VIF_DIRECT || opcode == VIF_DIRECTHL)
        {
            uint32_t qwCount = imm;
            if (qwCount == 0)
                qwCount = 65536;
            const uint32_t availableQw = (sizeBytes - pos) / 16u;
            const bool truncated = qwCount > availableQw;
            if (qwCount > availableQw)
                qwCount = availableQw;

            if (qwCount > 0)
            {
                const bool directHl = (opcode == VIF_DIRECTHL);
                submitGifPacket(GifPathId::Path2, data + pos, qwCount * 16, true, directHl);

                const uint32_t pendingImageQw = pendingGifImageQwc(data + pos, qwCount * 16u);
                if (pendingImageQw != 0u)
                {
                    m_vif1PendingPath2ImageQwc = pendingImageQw;
                    m_vif1PendingPath2DirectHl = directHl;
                }
            }

            pos += qwCount * 16;
            if (truncated)
            {
                pos = sizeBytes;
                break;
            }
            continue;
        }
        else if ((opcode & 0x60) == 0x60)
        {
            VifUnpackTimer unpackTimer(opcode, static_cast<uint8_t>(vif1_regs.mode & 3u), num);
            uint8_t vn = (opcode >> 2) & 0x3;
            uint8_t vl = opcode & 0x3;
            const bool maskEnable = (opcode & 0x10u) != 0u;
            int components = vn + 1;
            int bitsPerComponent = 32;
            switch (vl)
            {
            case 0:
                bitsPerComponent = 32;
                break;
            case 1:
                bitsPerComponent = 16;
                break;
            case 2:
                bitsPerComponent = 8;
                break;
            case 3:
                bitsPerComponent = (vn == 3) ? 4 : 16;
                break;
            default:
                break;
            }
            int bitsPerVector = (vl == 3 && vn == 3) ? 16 : (components * bitsPerComponent);
            uint32_t bytesPerVector = (bitsPerVector + 7) / 8;
            // UNPACK semantics: NUM is 8-bit and NUM==0 means 256 vectors (writes).
            const uint32_t writeVectorCount = (num == 0u) ? 256u : static_cast<uint32_t>(num);

            // STCYCL controls write cycles for UNPACK.
            uint32_t cl = vif1_regs.cycle & 0xFFu;
            uint32_t wl = (vif1_regs.cycle >> 8) & 0xFFu;
            if (cl == 0u)
                cl = 1u;
            if (wl == 0u)
                wl = 1u;

            uint32_t sourceVectorCount = writeVectorCount;
            if (cl < wl)
            {
                const uint32_t fullBlocks = writeVectorCount / wl;
                uint32_t remainder = writeVectorCount % wl;
                if (remainder > cl)
                    remainder = cl;
                sourceVectorCount = fullBlocks * cl + remainder;
            }

            uint32_t totalBytes = sourceVectorCount * bytesPerVector;
            totalBytes = (totalBytes + 3) & ~3u;
            unpackTimer.bytes = totalBytes;

            uint32_t vuAddr = (uint32_t)imm & 0x3FFu;
            if ((imm & 0x8000u) != 0u)
                vuAddr = (vuAddr + (vif1_regs.tops & 0x3FFu)) & 0x3FFu;

            const bool zeroExtend = (imm & 0x4000u) != 0u;

            if (m_vu1Data && totalBytes > 0 && pos + totalBytes <= sizeBytes)
            {
                const uint8_t *srcBase = data + pos;
                const uint32_t stmod = vif1_regs.mode & 3u;
                const bool offsetByRow = stmod == 1u && vn == 3 && vl != 3;
                if (cl >= wl && !maskEnable && (stmod == 0u || offsetByRow) &&
                    unpackSequential(m_vu1Data, srcBase, writeVectorCount, bytesPerVector, vuAddr,
                                     static_cast<uint32_t>(vl), static_cast<uint32_t>(vn), zeroExtend,
                                     PS2_VU1_DATA_SIZE, cl, wl, offsetByRow ? vif1_regs.row : nullptr))
                {
                    pos += totalBytes;
                    if (pos > sizeBytes)
                        break;
                    continue;
                }
                UnpackSpec spec;
                spec.vuData = m_vu1Data;
                spec.dataSize = PS2_VU1_DATA_SIZE;
                spec.srcBase = srcBase;
                spec.writeVectorCount = writeVectorCount;
                spec.sourceVectorCount = sourceVectorCount;
                spec.bytesPerVector = bytesPerVector;
                spec.vuAddr = vuAddr;
                spec.cl = cl;
                spec.wl = wl;
                spec.vl = vl;
                spec.vn = vn;
                spec.components = components;
                spec.maskEnable = maskEnable;
                spec.zeroExtend = zeroExtend;
                spec.regs = &vif1_regs;
                unpackGeneral(spec);
            }
            pos += totalBytes;

            if (pos > sizeBytes)
                break;
            continue;
        }
        else
        {
            continue;
        }
    }
}
