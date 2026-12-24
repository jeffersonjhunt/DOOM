/* One Off Doom: the POSIX file calls id's code uses (open, read, write, lseek, close, mkdir, and remove for a save
 * that failed, D10), over OODOS's file group. The SDK's library declares them in unistd.h and fcntl.h but doesn't
 * build them (unistd.h); SDK 0.3.0's builds close and unlink, on its own descriptors, and its remove calls them, so
 * remove is here too, or the library's close comes in beside this one (requirement C6 asks for them all). A
 * descriptor is OODOS's handle plus 2, as the library's stdio numbers its own; 0 to 2 are the console's. */
#include <stdarg.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <os.h>

int open (const char* name, int flags, ...)
{
    unsigned	mode = 0;
    unsigned	h;

    if ((flags & O_RDWR) == O_RDWR)
	mode = FSO_READ | FSO_WRITE;
    else if (flags & O_WRONLY)
	mode = FSO_WRITE;
    else
	mode = FSO_READ;
    if (flags & O_CREAT)
	mode |= FSO_CREATE;
    if (flags & O_TRUNC)
	mode |= FSO_TRUNC;
    if (flags & O_EXCL)
	mode |= FSO_EXCL;
    if (flags & O_APPEND)
	mode |= FSO_APPEND;
    if (fs_open (name, mode, &h))
	return -1;
    return (int)h + 2;
}

int __fastcall__ close (int fd)
{
    if (fd < 3)
	return fd < 0 ? -1 : 0;
    return fs_close ((unsigned)fd - 2) ? -1 : 0;
}

int __fastcall__ read (int fd, void* buf, unsigned count)
{
    unsigned	done;

    if (fd < 3 || fs_read ((unsigned)fd - 2, buf, count, &done))
	return -1;
    return (int)done;
}

int __fastcall__ write (int fd, const void* buf, unsigned count)
{
    unsigned	done;

    if (fd < 3 || fs_write ((unsigned)fd - 2, buf, count, &done))
	return -1;
    return (int)done;
}

off_t __fastcall__ lseek (int fd, off_t offset, int whence)
{
    unsigned long	pos;
    unsigned	w;

    w = whence == SEEK_CUR ? FSS_CUR : whence == SEEK_END ? FSS_END : FSS_SET;
    if (fd < 3 || fs_seek ((unsigned)fd - 2, offset, w, &pos))
	return -1;
    return (off_t)pos;
}

int mkdir (const char* name, ...)
{
    return fs_mkdir (name) ? -1 : 0;
}

int remove (const char* name)
{
    return fs_delete (name) ? -1 : 0;
}
