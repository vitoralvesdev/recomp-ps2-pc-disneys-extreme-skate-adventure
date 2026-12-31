// The game data the runtime reads, taken from the player's disc image with no outside tool: the disc files
// (original/extracted) and the sounds as PCM (assets/native/audio). The same result as
// scripts/Gerar-Codigo-Jogo.py --extract-to, scripts/mac/extract_vags.py, scripts/Instalar-Audios-Originais.py
// and scripts/music-recovery/install_music.py, which the developer build uses.
import CryptoKit
import Foundation

struct DiscError: LocalizedError {
    let errorDescription: String?
    init(_ text: String) { errorDescription = text }
}

private let sector = 2048
private let files = FileManager.default

private func le32(_ bytes: [UInt8], _ at: Int) throws -> Int {
    guard at >= 0, at + 4 <= bytes.count else { throw DiscError("Arquivo do jogo truncado.") }
    return Int(bytes[at]) | Int(bytes[at + 1]) << 8 | Int(bytes[at + 2]) << 16 | Int(bytes[at + 3]) << 24
}

private func be32(_ bytes: [UInt8], _ at: Int) -> Int {
    Int(bytes[at]) << 24 | Int(bytes[at + 1]) << 16 | Int(bytes[at + 2]) << 8 | Int(bytes[at + 3])
}

private func read(_ file: FileHandle, _ offset: Int, _ count: Int) throws -> [UInt8] {
    try file.seek(toOffset: UInt64(offset))
    let data = count == 0 ? Data() : try file.read(upToCount: count) ?? Data()
    guard data.count == count else { throw DiscError("Arquivo truncado.") }
    return [UInt8](data)
}

// MARK: disc image

private struct IsoEntry { let name: String, isDirectory: Bool, extent: Int, size: Int }

private func isoEntries(_ iso: FileHandle, _ extent: Int, _ length: Int) throws -> [IsoEntry] {
    let data = try read(iso, extent * sector, length)
    var entries: [IsoEntry] = [], at = 0
    while at + 33 < data.count {
        let size = Int(data[at])
        if size == 0 { at = (at / sector + 1) * sector; continue } // records do not cross sectors
        let start = at
        at += size
        let end = start + 33 + Int(data[start + 32])
        guard end <= data.count else { throw DiscError("Diretório inválido no disco.") }
        let raw = Array(data[(start + 33)..<end])
        if raw == [0] || raw == [1] { continue }
        let name = String(decoding: raw, as: UTF8.self).split(separator: ";", omittingEmptySubsequences: false)[0]
            .uppercased()
        if name == "." || name == ".." || name.contains("/") || name.contains("\\") {
            throw DiscError("Nome inesperado no disco: \(name)")
        }
        entries.append(IsoEntry(name: name, isDirectory: data[start + 25] & 2 != 0,
                                extent: try le32(data, start + 2), size: try le32(data, start + 10)))
    }
    return entries
}

/// Copies every file of the disc into `target`; files already there with the right size are kept.
private func extractDisc(_ url: URL, to target: URL, progress: (Double) -> Void) throws {
    let iso = try FileHandle(forReadingFrom: url)
    defer { try? iso.close() }
    let volume = try read(iso, 16 * sector, sector)
    guard Array(volume[1..<6]) == Array("CD001".utf8) else { throw DiscError("O arquivo não é uma imagem ISO 9660.") }
    let total = max((try? url.resourceValues(forKeys: [.fileSizeKey]).fileSize) ?? 1, 1)
    var done = 0
    var pending = [(target, try le32(volume, 158), try le32(volume, 166))]
    while let (folder, extent, length) = pending.popLast() {
        try files.createDirectory(at: folder, withIntermediateDirectories: true)
        for entry in try isoEntries(iso, extent, length) {
            let output = folder.appendingPathComponent(entry.name)
            if entry.isDirectory {
                pending.append((output, entry.extent, entry.size))
                continue
            }
            if (try? files.attributesOfItem(atPath: output.path)[.size] as? Int) == entry.size {
                done += entry.size
                progress(Double(done) / Double(total))
                continue
            }
            guard files.createFile(atPath: output.path, contents: nil) else {
                throw DiscError("Não foi possível gravar \(entry.name).")
            }
            let stream = try FileHandle(forWritingTo: output)
            defer { try? stream.close() }
            try iso.seek(toOffset: UInt64(entry.extent * sector))
            var left = entry.size
            while left > 0 {
                try autoreleasepool {
                    guard let block = try iso.read(upToCount: min(left, 1 << 22)), !block.isEmpty else {
                        throw DiscError("A imagem termina dentro de \(entry.name).")
                    }
                    try stream.write(contentsOf: block)
                    left -= block.count
                    done += block.count
                }
                progress(Double(done) / Double(total))
            }
        }
    }
}

// MARK: archives

private struct HedEntry { let offset: Int, size: Int, name: String }

private func hedEntries(_ url: URL) throws -> [HedEntry] {
    let bytes = [UInt8](try Data(contentsOf: url))
    var entries: [HedEntry] = [], at = 0
    while at + 8 <= bytes.count {
        let offset = try le32(bytes, at), size = try le32(bytes, at + 4)
        if offset == 0xffff_ffff { break }
        guard let end = bytes[(at + 8)...].firstIndex(of: 0) else { throw DiscError("Índice HED inválido.") }
        var name = String(decoding: bytes[(at + 8)..<end], as: UTF8.self).replacingOccurrences(of: "\\", with: "/")
        name = name.trimmingCharacters(in: CharacterSet(charactersIn: "/"))
        entries.append(HedEntry(offset: offset, size: size, name: name))
        at = (end + 4) & ~3
    }
    return entries
}

private func lzss(_ data: [UInt8], _ size: Int) throws -> [UInt8] {
    var ring = [UInt8](repeating: 32, count: 4096)
    var at = 0, write = 4096 - 18, flags = 0
    var out: [UInt8] = []
    out.reserveCapacity(size + 18)
    func next() throws -> Int {
        guard at < data.count else { throw DiscError("Dados comprimidos truncados.") }
        defer { at += 1 }
        return Int(data[at])
    }
    func put(_ byte: UInt8) {
        out.append(byte)
        ring[write] = byte
        write = (write + 1) & 0xfff
    }
    while out.count < size {
        flags >>= 1
        if flags & 0x100 == 0 { flags = try next() | 0xff00 }
        if flags & 1 != 0 {
            put(UInt8(try next()))
        } else {
            let low = try next(), high = try next()
            let start = low | (high & 0xf0) << 4
            for i in 0..<((high & 0x0f) + 3) { put(ring[(start + i) & 0xfff]) }
        }
    }
    return Array(out[0..<size])
}

/// The sound effects inside the .pre packages of SKATE4.WAD, keyed by their logical path.
private func soundEffects(_ game: URL) throws -> [String: [UInt8]] {
    let wad = try FileHandle(forReadingFrom: game.appendingPathComponent("SKATE4.WAD"))
    defer { try? wad.close() }
    var vags: [String: [UInt8]] = [:]
    for package in try hedEntries(game.appendingPathComponent("SKATE4.HED"))
    where package.name.lowercased().hasSuffix(".pre") {
        let data = try read(wad, package.offset, package.size)
        guard try le32(data, 4) == 0xabcd_0002 else { throw DiscError("Versão de PRE não suportada.") }
        var at = 12
        for _ in 0..<(try le32(data, 8)) {
            let size = try le32(data, at), packed = try le32(data, at + 4), length = try le32(data, at + 8)
            at += 12
            let stored = packed != 0 ? packed : size
            guard at + length + stored <= data.count else { throw DiscError("Pacote PRE truncado.") }
            var name = String(decoding: data[at..<(at + length)].prefix { $0 != 0 }, as: UTF8.self)
                .replacingOccurrences(of: "\\", with: "/").lowercased()
            name = name.trimmingCharacters(in: CharacterSet(charactersIn: "/"))
            at += length
            let body = at
            at += (stored + 3) & ~3
            if !name.hasSuffix(".vag") { continue }
            var content = Array(data[body..<(body + stored)])
            if packed != 0 { content = try lzss(content, size) }
            guard content.count == size, content.count >= 48, Array(content[0..<4]) == Array("VAGp".utf8) else {
                throw DiscError("VAG inválido: \(name)")
            }
            let stem = ((package.name.lowercased() as NSString).lastPathComponent as NSString).deletingPathExtension
            vags["\(stem)/\(name)"] = content
        }
    }
    return vags
}

// MARK: audio

private let filters = [(0, 0), (60, 0), (115, -52), (98, -55), (122, -60)]

private func decodeAdpcm(_ data: ArraySlice<UInt8>) throws -> (pcm: [Int16], start: Int, end: Int) {
    var pcm: [Int16] = []
    pcm.reserveCapacity(data.count / 16 * 28)
    var old = 0, older = 0, loopStart = 0, loopEnd = 0
    var at = data.startIndex
    while at + 15 < data.endIndex {
        let shift = Int(data[at] & 15), filter = Int(data[at] >> 4)
        if shift > 12 || filter > 4 { throw DiscError("ADPCM inválido.") }
        let flag = data[at + 1]
        if flag & 4 != 0 { loopStart = pcm.count }
        let (a, c) = filters[filter]
        for i in 2..<16 {
            let byte = Int(data[at + i])
            for nibble in [byte & 15, byte >> 4] {
                var sample = ((nibble >= 8 ? nibble - 16 : nibble) << 12) >> shift
                sample += (old * a + older * c + 32) >> 6
                sample = max(-32768, min(32767, sample))
                older = old
                old = sample
                pcm.append(Int16(sample))
            }
        }
        if flag & 1 != 0 {
            if flag & 2 != 0 { loopEnd = pcm.count }
            break
        }
        at += 16
    }
    return (pcm, loopStart, loopEnd)
}

private func wav(_ pcm: [Int16], rate: Int) -> Data {
    var out = Data(capacity: 44 + pcm.count * 2)
    func word<T: FixedWidthInteger>(_ value: T) { withUnsafeBytes(of: value.littleEndian) { out.append(contentsOf: $0) } }
    out.append(contentsOf: "RIFF".utf8)
    word(UInt32(36 + pcm.count * 2))
    out.append(contentsOf: "WAVEfmt ".utf8)
    word(UInt32(16)); word(UInt16(1)); word(UInt16(1)); word(UInt32(rate)); word(UInt32(rate * 2))
    word(UInt16(2)); word(UInt16(16))
    out.append(contentsOf: "data".utf8)
    word(UInt32(pcm.count * 2))
    pcm.withUnsafeBytes { out.append(contentsOf: $0) } // Apple Silicon is little-endian
    return out
}

private func sha256(_ data: Data) -> String {
    SHA256.hash(data: data).map { String(format: "%02x", $0) }.joined()
}

/// Writes assets/native/audio; catalog.tsv goes last, so that its presence means the set is complete.
private func installAudio(root: URL, game: URL, musicTool: URL, step: (Int, Double) -> Void) throws {
    let destination = root.appendingPathComponent("assets/native/audio")
    try files.createDirectory(at: destination.appendingPathComponent("files"), withIntermediateDirectories: true)
    var rows: [[String]] = [], keys = Set<String>()

    func add(_ key: String, _ name: String, _ loopStart: Int = 0, _ loopEnd: Int = 0) throws {
        guard keys.insert(key).inserted else { throw DiscError("Chave de áudio duplicada: \(key)") }
        let loops = loopEnd > loopStart ? (loopStart, loopEnd) : (0, 0)
        rows.append([key, "assets/native/audio/" + name, String(loops.0), String(loops.1)])
    }
    func store(_ data: Data) throws -> String {
        let name = "files/\(sha256(data)).wav"
        let target = destination.appendingPathComponent(name)
        if !files.fileExists(atPath: target.path) { try data.write(to: target, options: .atomic) }
        return name
    }

    var effects: [String: [UInt8]] = [:]
    for (path, content) in try soundEffects(game) {
        guard let marker = ("/" + path).range(of: "/sounds/vag/") else { throw DiscError("Caminho VAG inesperado: \(path)") }
        let tail = String(("/" + path)[marker.upperBound...].dropLast(4))
        if let other = effects[tail], other != content { throw DiscError("Sons diferentes no mesmo caminho: \(tail)") }
        effects[tail] = content
    }
    guard !effects.isEmpty else { throw DiscError("Nenhum efeito sonoro em SKATE4.WAD.") }
    for (index, tail) in effects.keys.sorted().enumerated() {
        let data = effects[tail]!
        let length = be32(data, 12), rate = be32(data, 16)
        guard length > 0, length <= data.count - 48, rate > 0 else { throw DiscError("Cabeçalho VAG inválido: \(tail)") }
        let (pcm, start, end) = try decodeAdpcm(data[48..<(48 + length)])
        guard !pcm.isEmpty else { throw DiscError("VAG sem amostras: \(tail)") }
        try add("sfx/" + tail, store(wav(pcm, rate: rate)), start, end)
        step(1, Double(index + 1) / Double(effects.count) * 0.2)
    }

    let stream = try FileHandle(forReadingFrom: game.appendingPathComponent("STREAMS/STREAMS.WAD"))
    defer { try? stream.close() }
    let streams = try hedEntries(game.appendingPathComponent("STREAMS/STREAMS.HED"))
    for (index, entry) in streams.enumerated() {
        try autoreleasepool {
            let data = try read(stream, entry.offset, entry.size)
            let pcm = try decodeAdpcm(data[...]).pcm
            guard !pcm.isEmpty else { throw DiscError("Stream sem amostras: \(entry.name)") }
            var name = entry.name.lowercased()
            if name.hasPrefix("streams/") { name.removeFirst(8) }
            // EZPCM.IRX plays streams at SPU pitch eePitch * 22050 / 48000: the voices are 22050 Hz.
            try add("stream/" + name, store(wav(pcm, rate: 22050)))
        }
        step(1, 0.2 + Double(index + 1) / Double(streams.count) * 0.8)
    }

    // The stereo music has its own decoder, the same program the developer build compiles.
    step(2, 0)
    let music = try hedEntries(game.appendingPathComponent("MUSIC/MUSIC.HED")).count
    let work = root.appendingPathComponent("music-work")
    try? files.removeItem(at: work)
    try files.createDirectory(at: work, withIntermediateDirectories: true)
    defer { try? files.removeItem(at: work) }
    let tool = Process(), pipe = Pipe()
    tool.executableURL = musicTool
    tool.arguments = [root.path, work.path]
    var environment = ProcessInfo.processInfo.environment
    environment["DISNEY_GAME_DIR"] = game.path
    tool.environment = environment
    tool.standardOutput = pipe
    try tool.run()
    var listing = "", tracks = 0
    while true {
        let data = pipe.fileHandleForReading.availableData // one line per decoded track
        if data.isEmpty { break }
        listing += String(decoding: data, as: UTF8.self)
        tracks = listing.split(separator: "\n").count
        step(2, Double(tracks) / Double(max(music, 1)))
    }
    tool.waitUntilExit()
    guard tool.terminationStatus == 0, tracks == music else { throw DiscError("A conversão das músicas falhou.") }
    for line in listing.split(separator: "\n") {
        let name = String(line.split(separator: "\t")[0])
        let source = work.appendingPathComponent("pcm/\(name).wav")
        let file = "files/\(sha256(try Data(contentsOf: source, options: .mappedIfSafe))).wav"
        let target = destination.appendingPathComponent(file)
        if !files.fileExists(atPath: target.path) { try files.moveItem(at: source, to: target) }
        try add("music/" + name, file)
    }

    try rows.map { $0.joined(separator: "\t") + "\n" }.joined()
        .write(to: destination.appendingPathComponent("catalog.tsv"), atomically: true, encoding: .utf8)
}

/// Builds `root/original/extracted` and `root/assets/native/audio`. `step` is 0 (disc), 1 (effects and voices)
/// or 2 (music), with the fraction done inside it.
func prepareDiscData(iso: URL, root: URL, musicTool: URL, step: (Int, Double) -> Void) throws {
    let game = root.appendingPathComponent("original/extracted")
    try? files.removeItem(at: root.appendingPathComponent("assets/native/audio/catalog.tsv"))
    step(0, 0)
    try extractDisc(iso, to: game) { step(0, $0) }
    for name in ["SLUS_206.07", "SKATE4.HED", "SKATE4.WAD", "STREAMS/STREAMS.WAD", "MUSIC/MUSIC.WAD"]
    where !files.fileExists(atPath: game.appendingPathComponent(name).path) {
        throw DiscError("Falta \(name) no disco.")
    }
    try installAudio(root: root, game: game, musicTool: musicTool, step: step)
}
