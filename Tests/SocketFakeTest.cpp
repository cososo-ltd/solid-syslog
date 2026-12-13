#include <errno.h>
#include <cstring>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "SocketFake.h"
#include "TestUtils.h"
#include "CppUTest/TestHarness.h"

using namespace CososoTesting;

// clang-format off
TEST_GROUP(SocketFake)
{
    void setup() override { SocketFake_Reset(); }
};
// clang-format on

TEST(SocketFake, RecvIncrementsCount)
{
    char buf[16];
    recv(3, buf, sizeof(buf), 0);
    CALLED_FAKE(SocketFake_Recv, ONCE);
}

TEST(SocketFake, RecvCapturesFd)
{
    char buf[16];
    recv(7, buf, sizeof(buf), 0);
    LONGS_EQUAL(7, SocketFake_LastRecvFd());
}

TEST(SocketFake, RecvCapturesBuf)
{
    char buf[16];
    recv(3, buf, sizeof(buf), 0);
    POINTERS_EQUAL(buf, SocketFake_LastRecvBuf());
}

TEST(SocketFake, RecvCapturesLen)
{
    char buf[16];
    recv(3, buf, sizeof(buf), 0);
    LONGS_EQUAL(sizeof(buf), SocketFake_LastRecvLen());
}

TEST(SocketFake, RecvCapturesFlags)
{
    char buf[16];
    recv(3, buf, sizeof(buf), 42);
    LONGS_EQUAL(42, SocketFake_LastRecvFlags());
}

TEST(SocketFake, RecvWouldBlockByDefault)
{
    char buf[16];
    errno = 0;
    LONGS_EQUAL(-1, recv(3, buf, sizeof(buf), 0));
    LONGS_EQUAL(EAGAIN, errno);
}

static struct sockaddr_un UnixAddress(const char* path)
{
    struct sockaddr_un address = {};
    address.sun_family = AF_UNIX;
    strncpy(address.sun_path, path, sizeof(address.sun_path) - 1U); // NOLINT(bugprone-not-null-terminated-result)
    return address;
}

TEST(SocketFake, ConnectKeepsThePathOfAUnixAddress)
{
    struct sockaddr_un address = UnixAddress("/run/a.sock");
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast) -- the sockets API takes its addresses this way
    LONGS_EQUAL(0, connect(3, reinterpret_cast<const struct sockaddr*>(&address), sizeof(address)));
    STRCMP_EQUAL("/run/a.sock", SocketFake_LastConnectPath());
}

TEST(SocketFake, SendtoKeepsThePathOfAUnixAddress)
{
    struct sockaddr_un address = UnixAddress("/run/s.sock");
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast) -- the sockets API takes its addresses this way
    sendto(3, "x", 1, 0, reinterpret_cast<const struct sockaddr*>(&address), sizeof(address));
    STRCMP_EQUAL("/run/s.sock", SocketFake_LastSendtoPath());
}

TEST(SocketFake, BindKeepsItsDescriptorAndPath)
{
    struct sockaddr_un address = UnixAddress("/run/b.sock");
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast) -- the sockets API takes its addresses this way
    LONGS_EQUAL(0, bind(5, reinterpret_cast<const struct sockaddr*>(&address), sizeof(address)));
    LONGS_EQUAL(1, SocketFake_BindCallCount());
    LONGS_EQUAL(5, SocketFake_LastBindFd());
    STRCMP_EQUAL("/run/b.sock", SocketFake_LastBindPath());
}

TEST(SocketFake, BindFailsOnceWithTheErrnoAsked)
{
    struct sockaddr_un address = UnixAddress("/run/b.sock");
    SocketFake_FailNextBindWithErrno(EADDRINUSE);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast) -- the sockets API takes its addresses this way
    LONGS_EQUAL(-1, bind(5, reinterpret_cast<const struct sockaddr*>(&address), sizeof(address)));
    LONGS_EQUAL(EADDRINUSE, errno);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast) -- the sockets API takes its addresses this way
    LONGS_EQUAL(0, bind(5, reinterpret_cast<const struct sockaddr*>(&address), sizeof(address)));
}

TEST(SocketFake, UnlinkKeepsItsPathAndFailsWhenAsked)
{
    SocketFake_FailNextUnlinkWithErrno(EACCES);
    LONGS_EQUAL(-1, unlink("/run/c.sock"));
    LONGS_EQUAL(EACCES, errno);
    STRCMP_EQUAL("/run/c.sock", SocketFake_LastUnlinkPath());
    LONGS_EQUAL(1, SocketFake_UnlinkCallCount());
}

TEST(SocketFake, UnlinkRemovesNothingUnlessAsked)
{
    LONGS_EQUAL(0, unlink("/nonexistent-directory/c.sock"));
}

TEST(SocketFake, UnlinkAskedToRemoveFilesAnswersAsTheRealCallDoes)
{
    SocketFake_UnlinkRemovesFiles();
    LONGS_EQUAL(-1, unlink("/nonexistent-directory/c.sock"));
    LONGS_EQUAL(ENOENT, errno);
}

TEST(SocketFake, LstatFindsNothingUntilABindAndASocketUntilAnUnlink)
{
    struct sockaddr_un address = UnixAddress("/run/f.sock");
    struct stat found = {};
    LONGS_EQUAL(-1, lstat("/run/f.sock", &found));
    LONGS_EQUAL(ENOENT, errno);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast) -- the sockets API takes its addresses this way
    LONGS_EQUAL(0, bind(5, reinterpret_cast<const struct sockaddr*>(&address), sizeof(address)));
    LONGS_EQUAL(0, lstat("/run/f.sock", &found));
    CHECK_TRUE(S_ISSOCK(found.st_mode));
    LONGS_EQUAL(0, unlink("/run/f.sock"));
    LONGS_EQUAL(-1, lstat("/run/f.sock", &found));
}

TEST(SocketFake, LstatFindsWhatATestSaysThePathHoldsWithTheIdentityItGives)
{
    struct stat found = {};
    SocketFake_SetPathHolds(SOCKETFAKE_PATH_HOLDS_A_FILE);
    SocketFake_SetFileIdentity(7UL, 9UL);
    LONGS_EQUAL(0, lstat("/run/g.sock", &found));
    CHECK_TRUE(S_ISREG(found.st_mode));
    LONGS_EQUAL(7, found.st_dev);
    LONGS_EQUAL(9, found.st_ino);
}

TEST(SocketFake, LstatFailsOnceWithTheErrnoATestGives)
{
    struct stat found = {};
    SocketFake_SetPathHolds(SOCKETFAKE_PATH_HOLDS_A_FILE);
    SocketFake_FailNextLstatWithErrno(EOVERFLOW);
    LONGS_EQUAL(-1, lstat("/run/i.sock", &found));
    LONGS_EQUAL(EOVERFLOW, errno);
    LONGS_EQUAL(0, lstat("/run/i.sock", &found));
}

TEST(SocketFake, ABindToldToMakeNoFileLeavesNothingAtThePath)
{
    struct sockaddr_un address = UnixAddress("/run/h.sock");
    struct stat found = {};
    SocketFake_BindMakesNoFile();
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast) -- the sockets API takes its addresses this way
    LONGS_EQUAL(0, bind(5, reinterpret_cast<const struct sockaddr*>(&address), sizeof(address)));
    LONGS_EQUAL(-1, lstat("/run/h.sock", &found));
}

TEST(SocketFake, AnEmptyDatagramIsGivenOnceAsAnyOtherIs)
{
    char buffer[4] = {};
    SocketFake_SetRecvData("", 0);
    LONGS_EQUAL(0, recv(3, buffer, sizeof(buffer), 0));
    LONGS_EQUAL(-1, recv(3, buffer, sizeof(buffer), 0));
}

TEST(SocketFake, FchmodKeepsItsDescriptorAndModeAndFailsWhenAsked)
{
    LONGS_EQUAL(0, fchmod(6, 0660));
    LONGS_EQUAL(6, SocketFake_LastFchmodFd());
    LONGS_EQUAL(0660, SocketFake_LastFchmodMode());
    SocketFake_FailNextFchmodWithErrno(EPERM);
    LONGS_EQUAL(-1, fchmod(6, 0660));
    LONGS_EQUAL(EPERM, errno);
    LONGS_EQUAL(2, SocketFake_FchmodCallCount());
}

TEST(SocketFake, ChmodKeepsItsPathAndModeAndFailsWhenAsked)
{
    LONGS_EQUAL(0, chmod("/run/d.sock", 0600));
    STRCMP_EQUAL("/run/d.sock", SocketFake_LastChmodPath());
    LONGS_EQUAL(0600, SocketFake_LastChmodMode());
    SocketFake_FailNextChmodWithErrno(EPERM);
    LONGS_EQUAL(-1, chmod("/run/d.sock", 0600));
    LONGS_EQUAL(EPERM, errno);
    LONGS_EQUAL(2, SocketFake_ChmodCallCount());
}

TEST(SocketFake, TheCallLogNamesTheCallsInOrder)
{
    socket(AF_UNIX, SOCK_DGRAM, 0);
    fchmod(6, 0600);
    unlink("/run/e.sock");
    chmod("/run/e.sock", 0600);
    close(6);
    STRCMP_EQUAL("socket fchmod unlink chmod close", SocketFake_CallLog());
}

TEST(SocketFake, RecvGivesTheDataSetOnceThenWouldBlock)
{
    char buf[16] = {};
    SocketFake_SetRecvData("abc", 3);
    LONGS_EQUAL(3, recv(3, buf, sizeof(buf), 0));
    MEMCMP_EQUAL("abc", buf, 3);
    LONGS_EQUAL(-1, recv(3, buf, sizeof(buf), 0));
}

TEST(SocketFake, RecvGivesNoMoreThanItsBufferHolds)
{
    char buf[2] = {};
    SocketFake_SetRecvData("abc", 3);
    LONGS_EQUAL(2, recv(3, buf, sizeof(buf), 0));
}
