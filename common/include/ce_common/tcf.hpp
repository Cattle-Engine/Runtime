#pragma once

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <unordered_map>


#include "ce_common/binary_reader.hpp"

using FileId = uint64_t;
using DirectoryId = uint64_t;
using ChunkId = uint64_t;

namespace CECommon::TCF {
    struct TCFDirectoryContents {
        struct File {
            std::string name;
            int64_t data_modified = 0;
        };

        struct Directory {
            std::string name;
            int64_t data_modified = 0;
        };

        std::vector<File> files;
        std::vector<Directory> directories;
    };

    class TCFFile;
    class TCFWriter;

    class TCFArchive {
      public:
        enum class CompressionType : uint8_t {
            Zstd = 0,
            LZ4 = 1,
            None = 2,
        };
        // May throw std::runtime if:
        // 1. the file does not exist
        // 2. it fails to parse the tcf archive
        explicit TCFArchive(const std::filesystem::path& path);
        explicit TCFArchive(std::istream& stream);

        TCFFile OpenFile(const std::string& path);
        void CloseFile(TCFFile& file);
        bool FileExists(const std::string& path) const;
        bool GetFileSize(const std::string& path, uint64_t& size) const;
        bool DirExists(const std::string& path) const;
        TCFDirectoryContents ListDirectory(const std::string& path) const;
        // Returns the time stamp that a directory was last modified. This is a Unix milisecond timestamp
        // returns false if the dir was not found
        bool GetDirLastModified(const std::string& path, int64_t& timestamp_ms);
      private:
        using BinaryReader = CECommon::FS::BinaryReader;
        friend class TCFFile;
        friend class TCFWriter;
        enum class Endianness : uint8_t {
            Little = 0,
            Big = 1,
        };

        static constexpr std::string_view kTCFMagic = "TCF";
        static constexpr uint8_t kVersion = 3;
        static constexpr Endianness kEndianness = Endianness::Little;
        static constexpr size_t kBufferSize = 64 * 1024; // NOLINT
        static constexpr uint64_t kHeaderSize = 128;
        static constexpr uint64_t kHeaderCrcLen = 0x20;
        static constexpr uint32_t kFileChunkSize = 256 * 1024;
        static constexpr uint64_t kMaxChunksPerFile = 1'000'000;
        static constexpr uint64_t kMaxFileCount = 10'000'000;
        static constexpr uint64_t kMaxNameSize = 255;

        enum class DirectoryContentType : uint8_t {
            Directory = 0,
            File = 1,
        };

        struct DirectoryContent {
            DirectoryContentType type;
            uint64_t id;
        };

        struct DirectoryInfo {
            uint64_t id;
            std::string name; // literally just its name
            uint64_t parent; 
            int64_t date_modified;
            std::vector<DirectoryContent> contents;
        };

        /*
            Directories:
            0 is the root directory aka '/'

            Directory info on disk:
            [uint64_id][int64_data_modified][uint32_name_size][name_data][uint64_parent]][uint64_content_end]
            
            content_end is an absolute archive offset immediately after the final
            DirectoryContent record.
            after that basic directory info we have the directory contents immediatly before content_end like:
            [directory_info][directory_content][content_end]

            Directory content:
            [uint8_type][uint64_file_or_directory_id]
            To indicate an empty directory content_end needs to be the same as content_start

            A directory must not contain two entries with the same name.

            File IDs are global to the archive and increase monotonically from 0. There can be NO dupilcate IDs
            Chunk IDs are local to each file and increase monotonically from 0.
            Directory IDs are global to the archive and increase monotonically from 0. There can be NO dupilcate IDS

            For file info on disk we do:
            [file_id][int64_date_modified][uint32_name_size][name_data][uint64_directory_parent][uint64_chunk_count][uint64_chunks_start_offset]

            For the chunk on disk we have this info. Chunks are stored in a contiguous block
            [uint64_chunk_id][uint32_crc32][uint8_compression_type][compressed_size][uncompressed_size][uint64_data_end_offset][data][0x0]

            Chunk IDs are per file, and go up by one per chunk. Chunks a read until a chunk ID is the same as the chunk
            count in the file info. If a chunk with the next ID (or there's no 0 chunk) you will get an error.

            data_modified in a directory and file record, is a unix timestamp, in miliseconds

            data_end_offset is an absolute archive offset immediately after the chunk's compressed data.
            uncompressed_size is for validation during decompression
        */
        struct FileInfo {
            struct Chunk {
                uint64_t offset;          // offset for the data end
                uint64_t compressed_size; // whenn compression is set to None, this is the same as uncompressed_size
                uint64_t uncompressed_size;
                CompressionType compression;
                uint32_t crc32;
            };

            uint64_t chunk_block_offset; // this is the absolute archive offset of the first byte of the first chunk
                                         // header for this file.
            uint64_t chunk_count;
            uint64_t id; // global to the entire archive
            uint64_t parent_directory;
            std::vector<Chunk> chunks; // vector position is the id
            int64_t date_modified;
            std::string name;
        };

        /*
            The header is at 0x00, [header][chunk_data][file_info][directory_table]
            Offset  Size
            0x00    3    magic "TCF"
            0x03    1    version
            0x04    1    endianness
            0x05    3    reserved
            0x08    8    file_info_offset
            0x10    8    file_count
            0x18    8    data_offset
            0x20    4    header crc32
            0x24    8    directory_table_offset
            0x2C    8    directory_count
            0x34    76   reserved
        */
        struct HeaderInfo {
            uint8_t version;
            uint64_t file_info_offset; // file info is at the end of the chunk block
            uint64_t directory_table_offset;
            uint64_t directory_count;
            uint64_t file_count;
            uint64_t data_offset;
            uint32_t crc;
        };

        std::unique_ptr<std::ifstream> mOwnedFile;
        std::istream& mFile;
        HeaderInfo mHeaderInfo;
        std::vector<DirectoryInfo> mDirectories;
        std::vector<FileInfo> mFiles;
        uint64_t mArchiveSize = 0;

        static uint32_t ReadLEU32(const uint8_t* p) {
            return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
                   (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
        }

        static uint64_t ReadLEU64(const uint8_t* p) {
            return static_cast<uint64_t>(p[0]) | (static_cast<uint64_t>(p[1]) << 8) |
                   (static_cast<uint64_t>(p[2]) << 16) | (static_cast<uint64_t>(p[3]) << 24) |
                   (static_cast<uint64_t>(p[4]) << 32) | (static_cast<uint64_t>(p[5]) << 40) |
                   (static_cast<uint64_t>(p[6]) << 48) | (static_cast<uint64_t>(p[7]) << 56);
        }

        bool ReadHeader(BinaryReader& reader);
        bool ReadDirectoryInfo(BinaryReader& reader);
        bool ReadFileInfo(BinaryReader& reader);
        bool FindFile(const std::string& path, FileId& file_id) const;
        bool ResolvePath(const std::string& path, DirectoryContentType type, uint64_t& id) const;
        void Parse(std::istream& stream);
    };

    enum class SeekMode {
        Start,
        Current,
        End,
    };

    class TCFFile {
      public:
        ~TCFFile();

        // if you use negative numbers this will move the offset backwards
        bool Seek(int64_t offset, SeekMode mode);
        uint64_t Tell() const;
        uint64_t Size() const;
        // moves the current offset forward by how many bytes size is
        // size is in bytes
        bool Read(void* destination, size_t size);
        bool IsValid() const;
        bool Eof() const;
        // Returns the time stamp that this file was last modified. This is a Unix milisecond timestamp
        int64_t GetLastModifiedTimestamp() const;
      private:
        friend class TCFArchive;

        bool ReadChunk(const TCFArchive::FileInfo::Chunk& chunk, std::vector<uint8_t>& output);
        bool GetChunkData(
            ChunkId chunk_id,
            const TCFArchive::FileInfo::Chunk& chunk,
            std::vector<uint8_t>*& data
        );
        TCFFile(TCFArchive& archive, uint64_t end_offset) : mTCFArchive(archive), mEndOffset(end_offset) {}

        static constexpr size_t kChunkCacheSize = 5;

        struct CachedChunk {
            ChunkId id = 0;
            std::vector<uint8_t> data;
            uint64_t last_used = 0;
            bool valid = false;
        };

        std::array<CachedChunk, kChunkCacheSize> mChunkCache;
        uint64_t mCacheClock = 0;

        TCFArchive& mTCFArchive;
        uint64_t mCurrentOffset = 0;
        const uint64_t mEndOffset;
        FileId mFileID = 0;
        bool mValid = false;
    };

    class TCFWriter {
        public:
            explicit TCFWriter(const std::string& path);
            explicit TCFWriter(std::ostream& stream);
            ~TCFWriter();

            TCFWriter(const TCFWriter&) = delete;
            TCFWriter& operator=(const TCFWriter&) = delete;

            // Applies to every file added after this call.
            // level 0 = codec default (zstd: 3, lz4: fast). For lz4, level > 0 uses LZ4HC.
            void SetCompression(TCFArchive::CompressionType compression, int level = 0);

            // Must be in the range [1, TCFArchive::kFileChunkSize]
            void SetChunkSize(size_t chunk_size);

            bool AddDirectory(const std::string& archive_path, int64_t date_modified = 0);
            bool AddFile(const std::string& archive_path, const void* data, size_t size, int64_t date_modified = 0);
            bool AddFileFromDisk(const std::string& archive_path, const std::filesystem::path& disk_path);

            // Recursively packs a directory. archive_path is the destination directory inside the archive ("" = root).
            bool AddDirectoryFromDisk(const std::string& archive_path, const std::filesystem::path& disk_path);

            // Writes the file table, directory table and header. No entries can be added afterwards.
            bool Finish();

            bool IsFinished() const;

        private:
            struct ChildRef {
                TCFArchive::DirectoryContentType type = TCFArchive::DirectoryContentType::File;
                uint64_t id = 0;
            };

            struct FileEntry {
                std::string name;
                int64_t date_modified = 0;
                uint64_t parent = 0;
                uint64_t chunk_count = 0;
                uint64_t chunk_block_offset = 0;
            };

            struct DirectoryEntry {
                std::string name;
                int64_t date_modified = 0;
                uint64_t parent = 0;
                std::vector<ChildRef> contents;
                std::unordered_map<std::string, ChildRef> children;
            };

            bool PrepareFile(const std::string& archive_path, std::vector<std::string>& components) const;
            bool EnsureDirectory(const std::vector<std::string>& components, size_t count, uint64_t& directory_id);
            bool CommitFile(const std::vector<std::string>& components, FileEntry&& entry);
            void Touch(uint64_t directory_id, int64_t date_modified);

            bool WriteChunk(const uint8_t* data, size_t size, FileEntry& entry);
            bool Compress(const uint8_t* data, size_t size, std::vector<uint8_t>& output) const;

            bool WriteFileInfo();
            bool WriteDirectoryTable(uint64_t directory_table_offset);
            bool WriteHeader(uint64_t file_info_offset, uint64_t directory_table_offset);

            std::unique_ptr<std::ofstream> mOwnedFile;
            std::ostream& mFile;
            std::vector<FileEntry> mFiles;
            std::vector<DirectoryEntry> mDirectories;
            std::vector<uint8_t> mScratch;

            TCFArchive::CompressionType mCompression = TCFArchive::CompressionType::Zstd;
            int mCompressionLevel = 0;
            size_t mChunkSize = TCFArchive::kFileChunkSize;
            bool mFinished = false;
    };
} // namespace CE::Common::FS::TCF