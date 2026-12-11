#include "Global.h"
#include "Rewind.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <zlib.h>

// The demo file, format 1 (docs/demo-format.md):
//   header:  "FTLRWD", version (u16), flags (u16)
//   chunk:   tag (4 characters), flags (u8; bit 0: the payload is zlib-compressed and starts with its uncompressed
//            length, u32), length (u32), payload, CRC-32C (u32) of everything from the tag to the payload's end
//   the last chunk, "END ", holds the SHA-256 of everything before it.
// Integers are little-endian. A recording first goes to a journal, the same format without "END ", appended chunk by
// chunk as it grows, so a crash loses at most the last few seconds; the finished demo is written from it at the end.
namespace Rewind
{
    namespace Demo
    {
        static const char MAGIC[6] = {'F', 'T', 'L', 'R', 'W', 'D'};
        static const uint16_t VERSION = 1;
        static const uint8_t COMPRESSED = 1;

        // ---- CRC-32C (Castagnoli: polynomial 0x1EDC6F41, reflected)
        uint32_t Crc32c(const void *data, size_t size, uint32_t crc)
        {
            static uint32_t table[256];
            static bool ready = false;
            if (!ready)
            {
                for (uint32_t i = 0; i < 256; ++i)
                {
                    uint32_t c = i;
                    for (int k = 0; k < 8; ++k) c = c & 1 ? (c >> 1) ^ 0x82F63B78u : c >> 1;
                    table[i] = c;
                }
                ready = true;
            }
            const uint8_t *p = (const uint8_t *)data;
            crc = ~crc;
            for (size_t i = 0; i < size; ++i) crc = table[(crc ^ p[i]) & 0xFF] ^ (crc >> 8);
            return ~crc;
        }

        // ---- SHA-256 (FIPS 180-4; the class is in Rewind.h: RewindData.cpp hashes the game's data with it too)
        static uint32_t Rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

            void Sha256::Compress()
            {
                static const uint32_t K[64] = {
                    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
                    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
                    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
                    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
                    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
                    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
                    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
                    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
                uint32_t w[64];
                for (int i = 0; i < 16; ++i)
                {
                    w[i] = (uint32_t)block[4 * i] << 24 | (uint32_t)block[4 * i + 1] << 16 | (uint32_t)block[4 * i + 2] << 8 |
                           block[4 * i + 3];
                }
                for (int i = 16; i < 64; ++i)
                {
                    uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
                    uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
                    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
                }
                uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
                for (int i = 0; i < 64; ++i)
                {
                    uint32_t t1 = hh + (Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
                    uint32_t t2 = (Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
                    hh = g;
                    g = f;
                    f = e;
                    e = d + t1;
                    d = c;
                    c = b;
                    b = a;
                    a = t1 + t2;
                }
                h[0] += a;
                h[1] += b;
                h[2] += c;
                h[3] += d;
                h[4] += e;
                h[5] += f;
                h[6] += g;
                h[7] += hh;
            }

            void Sha256::Add(const void *data, size_t size)
            {
                const uint8_t *p = (const uint8_t *)data;
                bits += (uint64_t)size * 8;
                while (size)
                {
                    // (Whole blocks copied at once: the game's data, megabytes, hashes at every start.)
                    size_t n = 64 - used < size ? 64 - used : size;
                    std::memcpy(block + used, p, n);
                    used += n;
                    p += n;
                    size -= n;
                    if (used == 64)
                    {
                        Compress();
                        used = 0;
                    }
                }
            }

            std::string Sha256::Digest()
            {
                uint64_t total = bits;
                uint8_t one = 0x80, zero = 0;
                Add(&one, 1);
                while (used != 56) Add(&zero, 1);
                uint8_t length[8];
                for (int i = 0; i < 8; ++i) length[i] = (uint8_t)(total >> (56 - 8 * i));
                Add(length, 8);
                std::string out(32, '\0');
                for (int i = 0; i < 8; ++i)
                {
                    for (int k = 0; k < 4; ++k) out[4 * i + k] = (char)(h[i] >> (24 - 8 * k));
                }
                return out;
            }

        // ---- Encodings

        void PutU32(std::string &out, uint32_t v)
        {
            for (int i = 0; i < 4; ++i) out += (char)(v >> (8 * i));
        }

        static uint32_t GetU32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

        void PutVarint(std::string &out, uint64_t v)
        {
            while (v >= 0x80)
            {
                out += (char)(v | 0x80);
                v >>= 7;
            }
            out += (char)v;
        }

        bool GetVarint(const std::string &in, size_t &at, uint64_t &v)
        {
            v = 0;
            for (int shift = 0; shift < 64 && at < in.size(); shift += 7)
            {
                uint8_t byte = (uint8_t)in[at++];
                v |= (uint64_t)(byte & 0x7F) << shift;
                if (!(byte & 0x80)) return true;
            }
            return false;
        }

        void PutSigned(std::string &out, int64_t v) { PutVarint(out, ((uint64_t)v << 1) ^ (uint64_t)(v >> 63)); }

        bool GetSigned(const std::string &in, size_t &at, int64_t &v)
        {
            uint64_t u;
            if (!GetVarint(in, at, u)) return false;
            v = (int64_t)(u >> 1) ^ -(int64_t)(u & 1);
            return true;
        }

        std::string Pairs(const std::vector<std::pair<std::string, std::string>> &pairs)
        {
            std::string out;
            for (const auto &pair : pairs)
            {
                PutVarint(out, pair.first.size());
                out += pair.first;
                PutVarint(out, pair.second.size());
                out += pair.second;
            }
            return out;
        }

        bool ParsePairs(const std::string &data, std::vector<std::pair<std::string, std::string>> &pairs)
        {
            size_t at = 0;
            while (at < data.size())
            {
                uint64_t n;
                if (!GetVarint(data, at, n) || n > data.size() - at) return false;
                std::string key = data.substr(at, (size_t)n);
                at += (size_t)n;
                if (!GetVarint(data, at, n) || n > data.size() - at) return false;
                // (No real HEAD, META or INIT comes near this many: a chunk of zeros reads as millions of empty pairs.)
                if (pairs.size() >= MAX_PAIRS) return false;
                pairs.emplace_back(key, data.substr(at, (size_t)n));
                at += (size_t)n;
            }
            return true;
        }

        // ---- Chunks

        static std::string Header()
        {
            std::string out(MAGIC, sizeof(MAGIC));
            out += (char)(VERSION & 0xFF);
            out += (char)(VERSION >> 8);
            out += '\0';
            out += '\0';
            return out;
        }

        // A compressed chunk keeps its compression only where it is smaller.
        static std::string EncodeChunk(const Chunk &chunk, bool compress)
        {
            std::string payload = chunk.data;
            uint8_t flags = 0;
            if (compress && !chunk.data.empty())
            {
                uLongf size = compressBound((uLong)chunk.data.size());
                std::string packed(size, '\0');
                if (compress2((Bytef *)&packed[0], &size, (const Bytef *)chunk.data.data(), (uLong)chunk.data.size(), 9) == Z_OK &&
                    size + 4 < chunk.data.size())
                {
                    payload.clear();
                    PutU32(payload, (uint32_t)chunk.data.size());
                    payload.append(packed.data(), size);
                    flags = COMPRESSED;
                }
            }
            std::string out = chunk.tag.substr(0, 4);
            out.resize(4, ' ');
            out += (char)flags;
            PutU32(out, (uint32_t)payload.size());
            out += payload;
            PutU32(out, Crc32c(out.data(), out.size(), 0));
            return out;
        }

        // One chunk at p (its tag, flags, length, payload and CRC-32C; `length` is the payload's), checked and unpacked.
        // `most`: the most it may unpack to. A compressed chunk's declared size is checked before anything is
        // allocated for it (running out of memory ends the game: Rewind's operator new doesn't throw), and its stream
        // must unpack to exactly that size.
        static bool DecodeChunk(const uint8_t *p, uint32_t length, size_t most, Chunk &chunk, std::string &error)
        {
            if (GetU32(p + 9 + length) != Crc32c(p, 9 + length, 0))
            {
                error = "a chunk's checksum is wrong";
                return false;
            }
            chunk.tag.assign((const char *)p, 4);
            if (p[4] & ~COMPRESSED)
            {
                error = "a chunk's flags aren't known";
                return false;
            }
            if (!(p[4] & COMPRESSED))
            {
                if (length > most)
                {
                    error = "it unpacks to too much";
                    return false;
                }
                chunk.data.assign((const char *)p + 9, length);
                return true;
            }
            if (length < 4)
            {
                error = "a compressed chunk without its size";
                return false;
            }
            const uint32_t declared = GetU32(p + 9);
            // (zlib packs at most about 1030 to 1.)
            if (declared > most || declared > MAX_CHUNK || (uint64_t)declared > ((uint64_t)length - 4) * 1040 + 64)
            {
                error = "it unpacks to too much";
                return false;
            }
            uLongf size = declared;
            chunk.data.assign(size, '\0');
            Bytef nothing = 0;
            int result = uncompress(size ? (Bytef *)&chunk.data[0] : &nothing, &size, p + 13, (uLong)length - 4);
            if (result != Z_OK || size != declared)
            {
                error = "a compressed chunk doesn't decompress";
                return false;
            }
            return true;
        }

        static bool CheckHeader(const std::string &bytes, std::string &error)
        {
            if (bytes.size() < 10 || std::memcmp(bytes.data(), MAGIC, sizeof(MAGIC)) != 0)
            {
                error = "not a demo file";
                return false;
            }
            uint16_t version = (uint8_t)bytes[6] | (uint8_t)bytes[7] << 8;
            if (version != VERSION)
            {
                error = "format version " + std::to_string(version) + ", this reads " + std::to_string(VERSION);
                return false;
            }
            return true;
        }

        // The chunks of a file: false when it isn't a demo. A chunk that fails its check, or is cut off, ends the list
        // (a journal after a crash); `complete` says whether "END " came and the SHA-256 matched.
        static bool ReadChunks(const std::string &bytes, std::vector<Chunk> &chunks, bool &complete, std::string &error)
        {
            complete = false;
            if (!CheckHeader(bytes, error)) return false;
            size_t at = 10, unpacked = 0;
            while (at + 13 <= bytes.size())
            {
                const uint8_t *p = (const uint8_t *)bytes.data() + at;
                uint32_t length = GetU32(p + 5);
                if (length > bytes.size() - at - 13)
                {
                    error = "a chunk is cut off";
                    return true;
                }
                Chunk chunk;
                if (chunks.size() >= MAX_CHUNKS)
                {
                    error = "it has too many chunks";
                    return true;
                }
                if (!DecodeChunk(p, length, std::min(MAX_CHUNK, MAX_UNPACKED - unpacked), chunk, error)) return true;
                unpacked += chunk.data.size();
                if (chunk.tag == "END ")
                {
                    Sha256 sha;
                    sha.Add(bytes.data(), at);
                    complete = chunk.data == sha.Digest();
                    if (!complete) error = "the SHA-256 doesn't match";
                    return true;
                }
                chunks.push_back(std::move(chunk));
                at += 13 + length;
            }
            if (at != bytes.size()) error = "a chunk is cut off";
            return true;
        }

        std::string DeflateWith(const std::string &data, const std::string &dictionary)
        {
            z_stream z;
            std::memset(&z, 0, sizeof(z));
            if (deflateInit(&z, 9) != Z_OK) return std::string();
            size_t from = dictionary.size() > 32768 ? dictionary.size() - 32768 : 0;   // (zlib's window)
            deflateSetDictionary(&z, (const Bytef *)dictionary.data() + from, (uInt)(dictionary.size() - from));
            std::string out(deflateBound(&z, (uLong)data.size()), '\0');
            z.next_in = (Bytef *)data.data();
            z.avail_in = (uInt)data.size();
            z.next_out = (Bytef *)&out[0];
            z.avail_out = (uInt)out.size();
            int result = deflate(&z, Z_FINISH);
            out.resize(z.total_out);
            deflateEnd(&z);
            return result == Z_STREAM_END ? out : std::string();
        }

        bool InflateWith(const std::string &packed, const std::string &dictionary, size_t size, std::string &out)
        {
            z_stream z;
            std::memset(&z, 0, sizeof(z));
            if (inflateInit(&z) != Z_OK) return false;
            if (size > MAX_SAVE)
            {
                inflateEnd(&z);
                return false;
            }
            out.assign(size, '\0');
            z.next_in = (Bytef *)packed.data();
            z.avail_in = (uInt)packed.size();
            z.next_out = (Bytef *)(size ? &out[0] : nullptr);
            z.avail_out = (uInt)size;
            int result = inflate(&z, Z_FINISH);
            if (result == Z_NEED_DICT)
            {
                size_t from = dictionary.size() > 32768 ? dictionary.size() - 32768 : 0;
                if (inflateSetDictionary(&z, (const Bytef *)dictionary.data() + from, (uInt)(dictionary.size() - from)) == Z_OK)
                    result = inflate(&z, Z_FINISH);
            }
            bool ok = result == Z_STREAM_END && z.total_out == size;
            inflateEnd(&z);
            return ok;
        }

        bool ReadFile(const std::string &path, std::string &bytes)
        {
            FILE *f = std::fopen(path.c_str(), "rb");
            if (!f) return false;
            char buffer[65536];
            size_t n;
            while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0) bytes.append(buffer, n);
            std::fclose(f);
            return true;
        }

        bool Read(const std::string &path, std::vector<Chunk> &chunks, bool &complete, std::string &error, size_t upTo)
        {
            std::string bytes;
            FILE *f = std::fopen(path.c_str(), "rb");
            if (!f)
            {
                error = "can't read it";
                return false;
            }
            char buffer[65536];
            size_t n;
            while (bytes.size() <= MAX_FILE && bytes.size() < upTo && (n = std::fread(buffer, 1, sizeof(buffer), f)) > 0) bytes.append(buffer, n);
            std::fclose(f);
            if (bytes.size() > upTo) bytes.resize(upTo);
            if (bytes.size() > MAX_FILE)
            {
                error = "it is too big for a demo";
                return false;
            }
            return ReadChunks(bytes, chunks, complete, error);
        }

        bool ReadStart(const std::string &path, std::vector<Chunk> &chunks, std::string &error)
        {
            FILE *f = std::fopen(path.c_str(), "rb");
            if (!f)
            {
                error = "can't read it";
                return false;
            }
            std::string header(10, '\0');
            header.resize(std::fread(&header[0], 1, header.size(), f));
            if (!CheckHeader(header, error))
            {
                std::fclose(f);
                return false;
            }
            std::string raw(9, '\0');
            size_t unpacked = 0;
            while (std::fread(&raw[0], 1, 9, f) == 9)
            {
                uint32_t length = GetU32((const uint8_t *)raw.data() + 5);
                if (raw.compare(0, 4, "HEAD") != 0 && raw.compare(0, 4, "META") != 0) break;
                // (A summary's chunks are small, and a demo has one HEAD and one META.)
                if (length > MAX_SUMMARY || chunks.size() >= 4)
                {
                    error = length > MAX_SUMMARY ? "its summary is too long" : "it has too many summaries";
                    break;
                }
                raw.resize(9 + (size_t)length + 4);
                if (std::fread(&raw[9], 1, length + 4, f) != length + 4)
                {
                    error = "a chunk is cut off";
                    break;
                }
                Chunk chunk;
                if (!DecodeChunk((const uint8_t *)raw.data(), length, MAX_SUMMARY - std::min(unpacked, MAX_SUMMARY), chunk, error)) break;
                unpacked += chunk.data.size();
                chunks.push_back(std::move(chunk));
                raw.resize(9);
            }
            std::fclose(f);
            return true;
        }

        bool IsDemo(const std::string &path)
        {
            char head[6] = {};
            FILE *f = std::fopen(path.c_str(), "rb");
            if (!f) return false;
            size_t n = std::fread(head, 1, sizeof(head), f);
            std::fclose(f);
            return n == sizeof(head) && std::memcmp(head, MAGIC, sizeof(MAGIC)) == 0;
        }

        // ---- The journal and the finished demo

        bool Journal::Open(const std::string &path)
        {
            Close();
            file = std::fopen(path.c_str(), "wb");
            size = 0;
            if (!file) return false;
            std::string header = Header();
            size += std::fwrite(header.data(), 1, header.size(), file);
            std::fflush(file);
            return true;
        }

        bool Journal::Reopen(const std::string &path)
        {
            Close();
            file = std::fopen(path.c_str(), "ab");
            size = file && std::fseek(file, 0, SEEK_END) == 0 && std::ftell(file) > 0 ? (uint64_t)std::ftell(file) : 0;
            return file != nullptr;
        }

        void Journal::Append(const Chunk &chunk, bool compress)
        {
            if (!file) return;
            std::string bytes = EncodeChunk(chunk, compress);
            size += std::fwrite(bytes.data(), 1, bytes.size(), file);
            std::fflush(file);
        }

        void Journal::Close()
        {
            if (file) std::fclose(file);
            file = nullptr;
        }

        // A demo's file from chunks: the header, HEAD, then `meta` (so a browser finds it in the first few KB), the
        // other chunks in their order (not META, nor a journal's SUSP), and "END ". Written to a temporary file first.
        static bool WriteDemo(const std::string &path, const std::vector<Chunk> &chunks, const Chunk &meta, std::string &error)
        {
            std::string out = Header();
            auto add = [&](const Chunk &chunk) {
                bool compress = chunk.tag == "INPT" || chunk.tag == "LOGS" || chunk.tag == "INDX" || chunk.tag == "INIT";
                out += EncodeChunk(chunk, compress);
            };
            for (const Chunk &chunk : chunks)
            {
                if (chunk.tag == "HEAD") add(chunk);
            }
            add(meta);
            for (const Chunk &chunk : chunks)
            {
                if (chunk.tag != "HEAD" && chunk.tag != "META" && chunk.tag != "SUSP") add(chunk);
            }
            Sha256 sha;
            sha.Add(out.data(), out.size());
            out += EncodeChunk(Chunk{"END ", sha.Digest()}, false);
            std::string temporary = path + ".tmp";
            FILE *f = std::fopen(temporary.c_str(), "wb");
            if (!f || std::fwrite(out.data(), 1, out.size(), f) != out.size())
            {
                if (f) std::fclose(f);
                error = "can't write " + temporary;
                return false;
            }
            if (std::fclose(f) != 0)
            {
                std::remove(temporary.c_str());
                error = "can't write " + temporary;
                return false;
            }
            if (!Files::Replace(temporary, path))
            {
                error = "can't rename " + temporary;
                return false;
            }
            return true;
        }

        // The demo from its journal.
        bool Finish(const std::string &journal, const std::string &path, const Chunk &meta, std::string &error,
                    const std::vector<Chunk> &extra, size_t upTo)
        {
            std::vector<Chunk> chunks;
            bool complete;
            // (With a demo's limits: a journal is the player's own, but a file of that name may be anyone's.)
            if (!Read(journal, chunks, complete, error, upTo)) return false;
            chunks.insert(chunks.end(), extra.begin(), extra.end());
            return WriteDemo(path, chunks, meta, error);
        }
    }
}
