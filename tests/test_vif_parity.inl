// Two hardware behaviours the port dropped, each with a counter because both were silent:
// a VIF MPG upload that runs past the top of VU micro memory wraps to address 0 instead of
// stopping there, and a PMODE write arriving through the GIF register path (offset 0x58)
// has to land in the same privileged register file the display request reads.
static void testVifMpgWrapsMicroMemory(PS2Runtime &runtime, std::vector<uint8_t> &ram)
{
    check(runtime.memory().initialize(ram.size()), "MPG wrap test initialized");
    uint8_t *code = runtime.memory().getVU1Code();
    check(code != nullptr, "VU1 micro memory is allocated");
    if (!code)
        return;

    const unsigned long long wrappedBefore = Ps2Profile::mpgWrapped.load();
    std::memset(code, 0x5Au, PS2_VU1_CODE_SIZE);

    // opcode 0x4A (MPG), imm 0x7FE -> destAddr 16368, num 8 -> 64 bytes, so the last 48
    // belong at address 0. The old code wrote 16 and discarded the rest.
    std::vector<uint8_t> packet(4u + 64u, 0u);
    const uint32_t cmd = (0x4Au << 24) | 0x7FEu | (8u << 16);
    std::memcpy(packet.data(), &cmd, sizeof(cmd));
    for (uint32_t i = 0; i < 64u; ++i)
        packet[4u + i] = static_cast<uint8_t>(0xC0u + i);

    runtime.memory().processVIF1Data(packet.data(), static_cast<uint32_t>(packet.size()));

    check(std::memcmp(code + PS2_VU1_CODE_SIZE - 16u, packet.data() + 4u, 16u) == 0,
          "MPG fills VU1 micro memory up to the last boundary");
    check(std::memcmp(code, packet.data() + 4u + 16u, 48u) == 0,
          "MPG continues the remainder at address 0 instead of dropping it");
    check(Ps2Profile::mpgWrapped.load() == wrappedBefore + 1ull,
          "the wrapped MPG upload is counted");

    // VU0 micro memory is 4KB, so the same ring applies at its own top: imm 0x1FF ->
    // destAddr 4088 with num 4 (32 bytes) leaves 8 bytes above and 24 to wrap.
    uint8_t *vu0Code = runtime.memory().getVU0Code();
    std::memset(vu0Code, 0x5Au, PS2_VU0_CODE_SIZE);
    std::vector<uint8_t> vif0(4u + 32u, 0u);
    const uint32_t vif0Cmd = (0x4Au << 24) | 0x1FFu | (4u << 16);
    std::memcpy(vif0.data(), &vif0Cmd, sizeof(vif0Cmd));
    for (uint32_t i = 0; i < 32u; ++i)
        vif0[4u + i] = static_cast<uint8_t>(0x10u + i);
    runtime.memory().processVIF0Data(vif0.data(), static_cast<uint32_t>(vif0.size()));
    check(std::memcmp(vu0Code + PS2_VU0_CODE_SIZE - 8u, vif0.data() + 4u, 8u) == 0,
          "MPG fills VU0 micro memory up to its 4KB boundary");
    check(std::memcmp(vu0Code, vif0.data() + 4u + 8u, 24u) == 0,
          "MPG wraps VU0 micro memory at its own 4KB top");
}

// VIF0 UNPACK only ever read 32-bit components: it copied `srcVec + c * 4` no matter how wide
// the source vector was, so a 16-bit, 8-bit or V4-5 upload pushed the neighbouring source
// vector's bytes into the lane and the collision microprogram decoded the wrong numbers. Each
// case below is a shape the sequential writer takes (STCYCL default 1/1, no MASK, STMOD 0) and
// checks the extension rule, not just the copy.
static void testVif0UnpackWidths(PS2Runtime &runtime, std::vector<uint8_t> &ram)
{
    check(runtime.memory().initialize(ram.size()), "VIF0 UNPACK test initialized");
    uint8_t *vu0Data = runtime.memory().getVU0Data();
    check(vu0Data != nullptr, "VU0 data memory is allocated");
    if (!vu0Data)
        return;

    auto lanesAt = [vu0Data](uint32_t vector)
    {
        uint32_t lanes[4] = {0u, 0u, 0u, 0u};
        std::memcpy(lanes, vu0Data + vector * 16u, sizeof(lanes));
        return std::array<uint32_t, 4>{lanes[0], lanes[1], lanes[2], lanes[3]};
    };

    // UNPACK formats are encoded inside the opcode byte here, the same way the VIF1 path
    // decodes them: vl = opcode & 3 selects 32/16/8/5-bit components and vn = (opcode >> 2) & 3
    // is the component count minus one. ZEXT is bit 14 of the immediate half and the destination
    // vector is its low ten bits.
    // opcode 0x65 = vl 1, vn 1 -> two 16-bit components, num 2, word address 0x20, ZEXT clear.
    {
        std::memset(vu0Data, 0u, PS2_VU0_DATA_SIZE);
        const uint8_t sentinel[8] = {0x11u, 0x22u, 0x33u, 0x44u, 0x55u, 0x66u, 0x77u, 0x88u};
        std::memcpy(vu0Data + 0x20u * 16u + 8u, sentinel, sizeof(sentinel));
        uint8_t payload[8] = {0xFFu, 0xFFu, 0x01u, 0x00u, 0x00u, 0x80u, 0x02u, 0x00u};
        std::vector<uint8_t> packet(4u + sizeof(payload), 0u);
        const uint32_t cmd = (0x65u << 24) | (2u << 16) | 0x20u;
        std::memcpy(packet.data(), &cmd, sizeof(cmd));
        std::memcpy(packet.data() + 4u, payload, sizeof(payload));
        runtime.memory().processVIF0Data(packet.data(), static_cast<uint32_t>(packet.size()));

        const auto first = lanesAt(0x20u);
        check(first[0] == 0xFFFFFFFFu && first[1] == 1u,
              "V2-16 sign-extends each half into a float field");
        check(first[2] == 0x44332211u && first[3] == 0x88776655u,
              "V2-16 leaves the untouched upper fields alone");
        const auto second = lanesAt(0x21u);
        check(second[0] == 0xFFFF8000u && second[1] == 2u,
              "V2-16 advances one vector per source vector");
    }

    // opcode 0x6A = vl 2, vn 2 -> three 8-bit components, num 1, word address 0x30, ZEXT set.
    {
        std::memset(vu0Data, 0u, PS2_VU0_DATA_SIZE);
        uint8_t payload[4] = {0x80u, 0x40u, 0x01u, 0xABu};
        std::vector<uint8_t> packet(4u + sizeof(payload), 0u);
        const uint32_t cmd = (0x6Au << 24) | (1u << 16) | 0x4000u | 0x30u;
        std::memcpy(packet.data(), &cmd, sizeof(cmd));
        std::memcpy(packet.data() + 4u, payload, sizeof(payload));
        runtime.memory().processVIF0Data(packet.data(), static_cast<uint32_t>(packet.size()));

        const auto vec = lanesAt(0x30u);
        check(vec[0] == 0x80u && vec[1] == 0x40u && vec[2] == 1u,
              "V3-8 zero-extends bytes when the ZEXT bit is set");
        check(vec[3] == 0u, "V3-8 does not consume the fourth payload byte");
    }

    // Same payload with ZEXT clear: the high bit of a byte becomes the sign of the field.
    {
        std::memset(vu0Data, 0u, PS2_VU0_DATA_SIZE);
        uint8_t payload[4] = {0x80u, 0x40u, 0x01u, 0xABu};
        std::vector<uint8_t> packet(4u + sizeof(payload), 0u);
        const uint32_t cmd = (0x6Au << 24) | (1u << 16) | 0x30u;
        std::memcpy(packet.data(), &cmd, sizeof(cmd));
        std::memcpy(packet.data() + 4u, payload, sizeof(payload));
        runtime.memory().processVIF0Data(packet.data(), static_cast<uint32_t>(packet.size()));

        const auto vec = lanesAt(0x30u);
        check(vec[0] == 0xFFFFFF80u && vec[1] == 0x40u && vec[2] == 1u,
              "V3-8 sign-extends a byte whose high bit is set when ZEXT is clear");
    }

    // opcode 0x6F = vl 3, vn 3 -> 5/5/5/1 packed in one 16-bit word, num 1, word address 0x40.
    // The payload is still rounded to a four-byte command, so the packet carries two pad bytes.
    {
        std::memset(vu0Data, 0u, PS2_VU0_DATA_SIZE);
        uint8_t payload[4] = {0x1Fu, 0xA0u, 0x00u, 0x00u}; // 0xA01F -> x=31, y=0, z=8, w=1
        std::vector<uint8_t> packet(4u + sizeof(payload), 0u);
        const uint32_t cmd = (0x6Fu << 24) | (1u << 16) | 0x40u;
        std::memcpy(packet.data(), &cmd, sizeof(cmd));
        std::memcpy(packet.data() + 4u, payload, sizeof(payload));
        runtime.memory().processVIF0Data(packet.data(), static_cast<uint32_t>(packet.size()));

        const auto vec = lanesAt(0x40u);
        check(vec[0] == 31u && vec[1] == 0u && vec[2] == 8u && vec[3] == 1u,
              "V4-5 splits one 16-bit word into 5/5/5/1 fields");
    }

    std::puts("PASS: VIF0 UNPACK decodes 16-bit, 8-bit and 5/5/5/1 payloads into VU0 memory");
}

static void testGifPmodeReachesPrivilegedRegisters(PS2Runtime &runtime, std::vector<uint8_t> &ram)
{
    check(runtime.memory().initialize(ram.size()), "PMODE routing test initialized");
    // The 0x58 branch writes through GS::m_privRegs, which only names PS2Memory's register
    // file after syncCoreSubsystems() binds it (the host does this at boot). Without that call
    // m_privRegs is null, the write is dropped silently and this test proves nothing.
    check(runtime.syncCoreSubsystems(), "GS is bound to the memory privileged register file");
    const unsigned long long countedBefore = Ps2Profile::pmodeViaGif.load();
    const uint64_t sentinel = 0x000000440000003Full;

    // GIF A+D register writes reach GS::writeRegister; 0x58 used to fall through the
    // default label, so the display request kept reading the PMODE from initialization.
    runtime.gs().writeRegister(0x58, sentinel);
    check(runtime.memory().gs().pmode == sentinel,
          "PMODE written through the GIF register path reaches the privileged register file");
    check(Ps2Profile::pmodeViaGif.load() == countedBefore + 1ull,
          "the GIF-sourced PMODE write is counted");

    std::puts("PASS: VIF MPG micro-memory wrap and GIF PMODE routing hold; no game launched");
}
