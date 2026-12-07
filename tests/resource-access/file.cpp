//----------------------------------------------------------------------------------------------------------------------
// File Resource Access Tests
//
// Permissions and symlinks are set up with POSIX calls, so these tests run on macOS and Linux only.
//----------------------------------------------------------------------------------------------------------------------

#include <algorithm>
#include <cerrno>
#include <doctest/doctest.h>
#include <memory>
#include <optional>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <variant>
#include <vector>

#ifdef __APPLE__
#include <sys/acl.h>
#include <sys/attr.h>
#include <sys/xattr.h>
#elif defined(__linux__)
#include <sys/xattr.h>
#endif
#include <wx/dir.h>
#include <wx/file.h>
#include <wx/filename.h>

// Resource Access
#include "resource-access/file.h"

// Test Support
#include "support/temporaryFolder.h"
#include "support/variant.h"

//----------------------------------------------------------------------------------------------------------------------

namespace
{
std::string buildAllBytes()
{
    std::string bytes;
    for(int value = 0; value < 256; ++value)
    {
        bytes += static_cast<char>(value);
    }
    return bytes;
}

// The low nine bits of the mode are the permission bits. `struct` is needed because stat is also a function.
unsigned int getPermissions(const wxString& path)
{
    struct stat info{};
    stat(path.fn_str(), &info);
    return static_cast<unsigned int>(info.st_mode) & 0777U;
}

bool isSymlink(const wxString& path)
{
    struct stat info{};
    return lstat(path.fn_str(), &info) == 0 && S_ISLNK(info.st_mode);
}

// An attribute in the user's own namespace, which needs no privilege. Linux names it with a user. prefix, and refuses
// it on a file system without extended attributes.
#ifdef __APPLE__
constexpr const char* ATTRIBUTE_NAME = "app.padish.test";

bool setAttribute(const wxString& path, const std::string& value)
{
    return setxattr(path.fn_str(), ATTRIBUTE_NAME, value.data(), value.size(), 0, 0) == 0;
}

std::string getAttribute(const wxString& path)
{
    std::string value(64, '\0');
    const ssize_t size = getxattr(path.fn_str(), ATTRIBUTE_NAME, value.data(), value.size(), 0, 0);
    value.resize(size < 0 ? 0 : static_cast<std::size_t>(size));
    return value;
}

// getattrlist() fills a buffer laid out exactly so: the length it wrote, then the date.
struct CreationDate
{
    std::uint32_t length;
    timespec created;
} __attribute__((aligned(4), packed));

timespec getCreationDate(const wxString& path)
{
    attrlist request{};
    request.bitmapcount = ATTR_BIT_MAP_COUNT;
    request.commonattr = ATTR_CMN_CRTIME;
    CreationDate date{};
    getattrlist(path.fn_str(), &request, &date, sizeof(date), 0);
    return date.created;
}
#elif defined(__linux__)
constexpr const char* ATTRIBUTE_NAME = "user.padish.test";

bool setAttribute(const wxString& path, const std::string& value)
{
    return setxattr(path.fn_str(), ATTRIBUTE_NAME, value.data(), value.size(), 0) == 0;
}

std::string getAttribute(const wxString& path)
{
    std::string value(64, '\0');
    const ssize_t size = getxattr(path.fn_str(), ATTRIBUTE_NAME, value.data(), value.size());
    value.resize(size < 0 ? 0 : static_cast<std::size_t>(size));
    return value;
}
#endif
}

//----------------------------------------------------------------------------------------------------------------------
// Loading
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("load reads every byte of a file")
{
    const TemporaryFolder folder;
    createFile(folder.getPath("bytes.bin"), buildAllBytes());
    createFile(folder.getPath("empty.txt"), "");

    CHECK(requireAlternative<FileLoad::Loaded>(FileResourceAccess::load(folder.getPath("bytes.bin"), ANY_SIZE)).bytes ==
          buildAllBytes());
    CHECK(requireAlternative<FileLoad::Loaded>(FileResourceAccess::load(folder.getPath("empty.txt"), ANY_SIZE))
              .bytes.empty());
}

TEST_CASE("load refuses a file over its limit without reading it")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("ten.txt");
    createFile(path, "0123456789");

    CHECK(std::holds_alternative<FileLoad::TooLarge>(FileResourceAccess::load(path, 9)));
    CHECK(requireAlternative<FileLoad::Loaded>(FileResourceAccess::load(path, 10)).bytes == "0123456789");
}

#ifdef __linux__
TEST_CASE("load reads a file the system reports as empty until it ends")
{
    CHECK(requireAlternative<FileLoad::Loaded>(FileResourceAccess::load("/proc/self/status", ANY_SIZE))
              .bytes.find("Name:") == 0);
    CHECK(std::holds_alternative<FileLoad::TooLarge>(FileResourceAccess::load("/proc/self/status", 4)));
}
#endif

TEST_CASE("load reports a missing file, also when its folder is missing")
{
    const TemporaryFolder folder;
    for(const wxString& path : { folder.getPath("missing.txt"), folder.getPath("missing/file.txt") })
    {
        CAPTURE(path);
        CHECK(requireAlternative<FileLoad::Missing>(FileResourceAccess::load(path, ANY_SIZE)).systemErrorCode ==
              ENOENT);
    }
}

TEST_CASE("load refuses a FIFO without waiting for a writer, and a device, and fails on a folder")
{
    const TemporaryFolder folder;
    const wxString fifo = folder.getPath("fifo");
    REQUIRE(mkfifo(fifo.fn_str(), 0600) == 0);

    CHECK(std::holds_alternative<FileLoad::NotAFile>(FileResourceAccess::load(fifo, ANY_SIZE)));
    CHECK(std::holds_alternative<FileLoad::NotAFile>(FileResourceAccess::load("/dev/zero", ANY_SIZE)));
    CHECK(
        requireAlternative<FileLoad::Failed>(FileResourceAccess::load(folder.getPath(""), ANY_SIZE)).systemErrorCode ==
        EISDIR);
}

TEST_CASE("load reports a file the user may not read")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("secret.txt");
    createFile(path, "secret");
    chmod(path.fn_str(), 0000);

    CHECK(requireAlternative<FileLoad::Failed>(FileResourceAccess::load(path, ANY_SIZE)).systemErrorCode == EACCES);
}

//----------------------------------------------------------------------------------------------------------------------
// Saving
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("save creates a new file that load reads back")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath(wxString::FromUTF8("caf\xC3\xA9.txt"));

    const FileSaveResult saved = FileResourceAccess::save(path, buildAllBytes(), FileAccess::USUAL);
    CHECK_FALSE(saved.systemErrorCode.has_value());
    CHECK(readFile(path) == buildAllBytes());
}

TEST_CASE("save replaces a file and keeps its permission bits")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    createFile(path, "old");
    chmod(path.fn_str(), 0640);

    const FileSaveResult saved = FileResourceAccess::save(path, "new", FileAccess::USUAL);
    CHECK_FALSE(saved.systemErrorCode.has_value());
    CHECK(readFile(path) == "new");
    CHECK(getPermissions(path) == 0640U);
}

TEST_CASE("save with FileAccess::OWNER_ONLY leaves a new file and a replaced one to this user alone")
{
    const TemporaryFolder folder;
    const wxString created = folder.getPath("created.txt");
    const wxString replaced = folder.getPath("replaced.txt");
    createFile(replaced, "old");
    chmod(replaced.fn_str(), 0644);
    const mode_t mask = umask(022);

    const FileSaveResult first = FileResourceAccess::save(created, "new", FileAccess::OWNER_ONLY);
    const FileSaveResult second = FileResourceAccess::save(replaced, "new", FileAccess::OWNER_ONLY);
    umask(mask);
    CHECK_FALSE(first.systemErrorCode.has_value());
    CHECK_FALSE(second.systemErrorCode.has_value());
    CHECK(getPermissions(created) == 0600U);
    CHECK(getPermissions(replaced) == 0600U);
    CHECK(readFile(replaced) == "new");
}

TEST_CASE("save replaces a file in another of the user's groups, and keeps the group")
{
    // A group the user is in besides their own, which they may give their files to without being root.
    const int groupCount = getgroups(0, nullptr);
    std::vector<gid_t> groups(static_cast<std::size_t>(std::max(groupCount, 0)));
    groups.resize(static_cast<std::size_t>(std::max(getgroups(groupCount, groups.data()), 0)));
    const auto other = std::find_if(groups.begin(), groups.end(), [](gid_t group) { return group != getegid(); });
    if(other == groups.end())
    {
        return;
    }

    const TemporaryFolder folder;
    const wxString path = folder.getPath("shared.txt");
    createFile(path, "old");
    REQUIRE(chown(path.fn_str(), static_cast<uid_t>(-1), *other) == 0);
    struct stat before{};
    stat(path.fn_str(), &before);

    const FileSaveResult saved = FileResourceAccess::save(path, "new", FileAccess::USUAL);
    struct stat after{};
    stat(path.fn_str(), &after);
    CHECK_FALSE(saved.systemErrorCode.has_value());
    CHECK_FALSE(saved.writtenInPlace);
    CHECK(after.st_ino != before.st_ino);
    CHECK(after.st_gid == *other);
}

#ifdef __APPLE__
TEST_CASE("save replaces a file whose group comes from its folder, as /tmp's wheel does on macOS")
{
    // macOS gives a new file its folder's group, so the user's own file in /tmp is in wheel, which the user isn't.
    const wxString path = wxString::Format("/tmp/padish-test-%d.txt", static_cast<int>(getpid()));
    createFile(path, "old");
    struct stat before{};
    stat(path.fn_str(), &before);

    const FileSaveResult saved = FileResourceAccess::save(path, "new", FileAccess::USUAL);
    struct stat after{};
    stat(path.fn_str(), &after);
    wxRemoveFile(path);
    CHECK_FALSE(saved.systemErrorCode.has_value());
    CHECK_FALSE(saved.writtenInPlace);
    CHECK(after.st_ino != before.st_ino);
    CHECK(after.st_gid == before.st_gid);
}
#endif

TEST_CASE("save refuses a read-only file and leaves it as it was")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("readOnly.txt");
    createFile(path, "old");
    chmod(path.fn_str(), 0444);

    const FileSaveResult saved = FileResourceAccess::save(path, "new", FileAccess::USUAL);
    CHECK(saved.systemErrorCode == EACCES);
    CHECK(readFile(path) == "old");
    CHECK(getPermissions(path) == 0444U);
}

TEST_CASE("save writes in place in a folder the user can't create files in")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    createFile(path, "old");

    // A writable file in a folder the user can't write: the temporary file can't be created next to it.
    chmod(folder.getRootPath().fn_str(), 0555);

    const FileSaveResult saved = FileResourceAccess::save(path, "new", FileAccess::USUAL);
    CHECK_FALSE(saved.systemErrorCode.has_value());
    CHECK(saved.writtenInPlace);
    CHECK(readFile(path) == "new");

    wxArrayString files;
    CHECK(wxDir::GetAllFiles(folder.getRootPath(), &files) == 1);
}

TEST_CASE("save writes a file with hard links in place, so every name sees the new text")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("notes.txt");
    const wxString other = folder.getPath("other.txt");
    createFile(path, "old");
    REQUIRE(link(path.fn_str(), other.fn_str()) == 0);

    const FileSaveResult saved = FileResourceAccess::save(path, "new", FileAccess::USUAL);
    CHECK_FALSE(saved.systemErrorCode.has_value());
    CHECK(saved.writtenInPlace);
    CHECK(readFile(other) == "new");
}

TEST_CASE("a failed save creates nothing")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("missing/notes.txt");

    const FileSaveResult saved = FileResourceAccess::save(path, "new", FileAccess::USUAL);
    CHECK(saved.systemErrorCode == ENOENT);
    CHECK_FALSE(saved.writtenInPlace);

    wxArrayString files;
    CHECK(wxDir::GetAllFiles(folder.getRootPath(), &files) == 0);
}

TEST_CASE("save gives a new file the mode the umask allows")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("new.txt");
    const mode_t mask = umask(022);

    const FileSaveResult saved = FileResourceAccess::save(path, "new", FileAccess::USUAL);
    umask(mask);
    CHECK_FALSE(saved.systemErrorCode.has_value());
    CHECK(getPermissions(path) == 0644U);
}

#if defined(__APPLE__) || defined(__linux__)
TEST_CASE("save keeps a file's extended attributes")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("tagged.txt");
    createFile(path, "old");
    if(!setAttribute(path, "red"))
    {
        MESSAGE("This file system has no extended attributes");
        return;
    }

    const FileSaveResult saved = FileResourceAccess::save(path, "new", FileAccess::USUAL);
    CHECK_FALSE(saved.systemErrorCode.has_value());
    CHECK_FALSE(saved.writtenInPlace);
    CHECK(readFile(path) == "new");
    CHECK(getAttribute(path) == "red");
}
#endif

#ifdef __APPLE__
TEST_CASE("save keeps a file's creation date")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("dated.txt");
    createFile(path, "old");
    const timespec created = getCreationDate(path);

    const FileSaveResult saved = FileResourceAccess::save(path, "new", FileAccess::USUAL);
    CHECK_FALSE(saved.systemErrorCode.has_value());
    const timespec kept = getCreationDate(path);
    CHECK(kept.tv_sec == created.tv_sec);
    CHECK(kept.tv_nsec == created.tv_nsec);
}

TEST_CASE("a save that can't replace a file guarded against deletion leaves no temporary file")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("guarded.txt");
    createFile(path, "old");
    acl_t guard = acl_from_text("!#acl 1\ngroup:ABCDEFAB-CDEF-ABCD-EFAB-CDEF0000000C:everyone:12:deny:delete\n");
    REQUIRE(guard != nullptr);
    REQUIRE(acl_set_file(path.fn_str(), ACL_TYPE_EXTENDED, guard) == 0);
    acl_free(guard);

    const FileSaveResult saved = FileResourceAccess::save(path, "new", FileAccess::USUAL);
    const std::vector<wxString> files = FileResourceAccess::listFiles(folder.getRootPath());

    // Without the ACL, so the folder can be deleted.
    acl_t empty = acl_init(0);
    for(const wxString& name : files)
    {
        acl_set_file(folder.getPath(name).fn_str(), ACL_TYPE_EXTENDED, empty);
    }
    acl_free(empty);

    CHECK(saved.systemErrorCode.has_value());
    CHECK(files == std::vector<wxString>{ "guarded.txt" });
    CHECK(readFile(path) == "old");
}
#endif

//----------------------------------------------------------------------------------------------------------------------
// Symlinks
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("save writes through a chain of symlinks and keeps the links")
{
    const TemporaryFolder folder;
    createFile(folder.getPath("target.txt"), "old");
    REQUIRE(symlink("target.txt", folder.getPath("first.txt").fn_str()) == 0);
    REQUIRE(symlink("first.txt", folder.getPath("second.txt").fn_str()) == 0);

    const FileSaveResult saved = FileResourceAccess::save(folder.getPath("second.txt"), "new", FileAccess::USUAL);
    CHECK_FALSE(saved.systemErrorCode.has_value());
    CHECK(isSymlink(folder.getPath("first.txt")));
    CHECK(isSymlink(folder.getPath("second.txt")));
    CHECK(readFile(folder.getPath("target.txt")) == "new");
}

TEST_CASE("save writes through symlinks whose targets have non-ASCII names")
{
    const TemporaryFolder folder;
    const wxString sameFolderTarget = folder.getPath(wxString::FromUTF8("caf\xC3\xA9.txt"));
    createFile(sameFolderTarget, "old");
    REQUIRE(symlink("caf\xC3\xA9.txt", folder.getPath("first.txt").fn_str()) == 0);

    const wxString otherFolder = folder.getPath(wxString::FromUTF8("dossier-\xC3\xA9"));
    mkdir(otherFolder.fn_str(), 0755);
    createFile(otherFolder + "/cible.txt", "old");
    REQUIRE(symlink("dossier-\xC3\xA9/cible.txt", folder.getPath("second.txt").fn_str()) == 0);

    CHECK_FALSE(
        FileResourceAccess::save(folder.getPath("first.txt"), "new", FileAccess::USUAL).systemErrorCode.has_value());
    CHECK_FALSE(
        FileResourceAccess::save(folder.getPath("second.txt"), "new", FileAccess::USUAL).systemErrorCode.has_value());
    CHECK(isSymlink(folder.getPath("first.txt")));
    CHECK(isSymlink(folder.getPath("second.txt")));
    CHECK(readFile(sameFolderTarget) == "new");
    CHECK(readFile(otherFolder + "/cible.txt") == "new");

    wxArrayString files;
    CHECK(wxDir::GetAllFiles(folder.getRootPath(), &files) == 4);
}

TEST_CASE("save through a symlink to a missing file creates the file and keeps the link")
{
    const TemporaryFolder folder;
    REQUIRE(symlink("missing.txt", folder.getPath("link.txt").fn_str()) == 0);

    const FileSaveResult saved = FileResourceAccess::save(folder.getPath("link.txt"), "new", FileAccess::USUAL);
    CHECK_FALSE(saved.systemErrorCode.has_value());
    CHECK(isSymlink(folder.getPath("link.txt")));
    CHECK(readFile(folder.getPath("missing.txt")) == "new");
}

TEST_CASE("save refuses a symlink loop and leaves the links as they were")
{
    const TemporaryFolder folder;
    REQUIRE(symlink("second.txt", folder.getPath("first.txt").fn_str()) == 0);
    REQUIRE(symlink("first.txt", folder.getPath("second.txt").fn_str()) == 0);

    const FileSaveResult saved = FileResourceAccess::save(folder.getPath("first.txt"), "new", FileAccess::USUAL);
    CHECK(saved.systemErrorCode == ELOOP);
    CHECK(isSymlink(folder.getPath("first.txt")));
    CHECK(isSymlink(folder.getPath("second.txt")));
}

TEST_CASE("exists finds a file, but not a missing file or a folder")
{
    const TemporaryFolder folder;
    createFile(folder.getPath("present.txt"), "here");
    mkdir(folder.getPath("folder").fn_str(), 0755);

    CHECK(FileResourceAccess::exists(folder.getPath("present.txt")));
    CHECK_FALSE(FileResourceAccess::exists(folder.getPath("missing.txt")));
    CHECK_FALSE(FileResourceAccess::exists(folder.getPath("folder")));
}

TEST_CASE("isSameFile matches different paths to one file")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("file.txt");
    createFile(path, "text");
    mkdir(folder.getPath("folder").fn_str(), 0755);
    REQUIRE(symlink(folder.getRootPath().fn_str(), folder.getPath("link").fn_str()) == 0);
    REQUIRE(link(path.fn_str(), folder.getPath("hard.txt").fn_str()) == 0);

    CHECK(FileResourceAccess::isSameFile(path, path));
    CHECK(FileResourceAccess::isSameFile(path, folder.getPath("folder/../file.txt")));
    CHECK(FileResourceAccess::isSameFile(path, folder.getPath("link/file.txt")));
    CHECK(FileResourceAccess::isSameFile(path, folder.getPath("hard.txt")));
}

TEST_CASE("isSameFile tells files apart, and matches a missing file only by its path")
{
    const TemporaryFolder folder;
    createFile(folder.getPath("first.txt"), "same text");
    createFile(folder.getPath("second.txt"), "same text");

    CHECK_FALSE(FileResourceAccess::isSameFile(folder.getPath("first.txt"), folder.getPath("second.txt")));
    CHECK_FALSE(FileResourceAccess::isSameFile(folder.getPath("first.txt"), folder.getPath("missing.txt")));
    CHECK(FileResourceAccess::isSameFile(folder.getPath("missing.txt"), folder.getPath("missing.txt")));
}

TEST_CASE("getStamp reads the file at the end of a symlink, and gives nothing for a missing file")
{
    const TemporaryFolder folder;
    createFile(folder.getPath("target.txt"), "text");
    REQUIRE(symlink("target.txt", folder.getPath("link.txt").fn_str()) == 0);

    const std::optional<FileStamp> target = FileResourceAccess::getStamp(folder.getPath("target.txt"));
    const std::optional<FileStamp> link = FileResourceAccess::getStamp(folder.getPath("link.txt"));
    REQUIRE(target.has_value());
    REQUIRE(link.has_value());
    CHECK(target->size == 4);
    CHECK(link->modified == target->modified);
    CHECK(link->size == target->size);
    CHECK(link->index == target->index);
    CHECK_FALSE(FileResourceAccess::getStamp(folder.getPath("missing.txt")).has_value());
}

//----------------------------------------------------------------------------------------------------------------------
// Folders
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("createFolder creates the folders above it, and accepts a folder that exists")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("one/two");

    CHECK(FileResourceAccess::createFolder(path));
    CHECK(wxDir::Exists(path));
    CHECK(FileResourceAccess::createFolder(path));
}

TEST_CASE("createFolder and lockFile create what they make for this user alone")
{
    const TemporaryFolder folder;
    const mode_t mask = umask(022);
    const bool isCreated = FileResourceAccess::createFolder(folder.getPath("one/two"));
    const std::unique_ptr<wxFile> lock = FileResourceAccess::lockFile(folder.getPath("one/lock"));
    umask(mask);

    CHECK(isCreated);
    CHECK(lock != nullptr);
    CHECK(getPermissions(folder.getPath("one")) == 0700U);
    CHECK(getPermissions(folder.getPath("one/two")) == 0700U);
    CHECK(getPermissions(folder.getPath("one/lock")) == 0600U);
}

TEST_CASE("listFiles names the files in a folder, hidden ones included, but not its folders")
{
    const TemporaryFolder folder;
    createFile(folder.getPath("first.txt"), "one");
    createFile(folder.getPath(".hidden"), "two");
    mkdir(folder.getPath("folder").fn_str(), 0755);

    std::vector<wxString> names = FileResourceAccess::listFiles(folder.getRootPath());
    std::sort(names.begin(), names.end());
    CHECK(names == std::vector<wxString>{ ".hidden", "first.txt" });
    CHECK(FileResourceAccess::listFiles(folder.getPath("missing")).empty());
}

TEST_CASE("deleteFile removes a file and reports a missing one")
{
    const TemporaryFolder folder;
    createFile(folder.getPath("file.txt"), "text");

    CHECK(FileResourceAccess::deleteFile(folder.getPath("file.txt")));
    CHECK_FALSE(wxFileName::FileExists(folder.getPath("file.txt")));
    CHECK_FALSE(FileResourceAccess::deleteFile(folder.getPath("file.txt")));
}

//----------------------------------------------------------------------------------------------------------------------
// Locking
//----------------------------------------------------------------------------------------------------------------------

TEST_CASE("lockFile refuses a file another lock holds, until that lock is released")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("lock");

    std::unique_ptr<wxFile> first = FileResourceAccess::lockFile(path);
    CHECK(first != nullptr);
    CHECK(FileResourceAccess::lockFile(path) == nullptr);

    first.reset();
    CHECK(FileResourceAccess::lockFile(path) != nullptr);
}

TEST_CASE("lockFile fails in a folder that doesn't exist")
{
    const TemporaryFolder folder;
    CHECK(FileResourceAccess::lockFile(folder.getPath("missing/lock")) == nullptr);
}

TEST_CASE("shareFile shares its lock, and hasOtherLocks finds the others")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("lock");

    const wxString checkPath = folder.getPath("check");

    const std::unique_ptr<wxFile> first = FileResourceAccess::shareFile(path);
    REQUIRE(first != nullptr);
    CHECK_FALSE(FileResourceAccess::hasOtherLocks(*first, checkPath));

    std::unique_ptr<wxFile> second = FileResourceAccess::shareFile(path);
    REQUIRE(second != nullptr);
    CHECK(FileResourceAccess::hasOtherLocks(*first, checkPath));
    CHECK(FileResourceAccess::hasOtherLocks(*second, checkPath));

    // Asking keeps the lock shared, so the answer stays the same and an exclusive lock is still refused.
    CHECK(FileResourceAccess::hasOtherLocks(*first, checkPath));
    CHECK(FileResourceAccess::lockFile(path) == nullptr);

    second.reset();
    CHECK_FALSE(FileResourceAccess::hasOtherLocks(*first, checkPath));
    CHECK(FileResourceAccess::lockFile(path) == nullptr);

    // The check let go of its own lock.
    CHECK(FileResourceAccess::lockFile(checkPath) != nullptr);
}

TEST_CASE("hasOtherLocks counts another copy in the middle of its own check as running")
{
    const TemporaryFolder folder;
    const wxString path = folder.getPath("lock");
    const wxString checkPath = folder.getPath("check");

    const std::unique_ptr<wxFile> shared = FileResourceAccess::shareFile(path);
    REQUIRE(shared != nullptr);
    const std::unique_ptr<wxFile> checking = FileResourceAccess::lockFile(checkPath);
    REQUIRE(checking != nullptr);
    CHECK(FileResourceAccess::hasOtherLocks(*shared, checkPath));

    // Its own lock is still shared, so a copy starting now still sees it.
    CHECK(FileResourceAccess::lockFile(path) == nullptr);
}

TEST_CASE("shareFile fails in a folder that doesn't exist")
{
    const TemporaryFolder folder;
    CHECK(FileResourceAccess::shareFile(folder.getPath("missing/lock")) == nullptr);
}

//----------------------------------------------------------------------------------------------------------------------
