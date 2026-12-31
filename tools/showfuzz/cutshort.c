/*
  Q Light Controller Plus - qlcconsole fork
  cutshort.c

  Copyright (C) Branson Matheson

  Licensed under the Apache License, Version 2.0 (the "License");
  you may not use this file except in compliance with the License.
  You may obtain a copy of the License at

      http://www.apache.org/licenses/LICENSE-2.0.txt

  Unless required by applicable law or agreed to in writing, software
  distributed under the License is distributed on an "AS IS" BASIS,
  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
  See the License for the specific language governing permissions and
  limitations under the License.
*/

/* Preloaded (LD_PRELOAD) into RoundTrip_Test, never into the app: the file
   calls a save makes, cut short wherever the test says (README.md).
   cutshort_at(n, how, error): of the calls this thread makes from now on, the
   n-th fails with error (1), all do from the n-th on (2), or the program ends
   there (3). cutshort_off() stops that and says how many there were. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <sys/types.h>
#include <unistd.h>
static __thread int armed;
static int at, mode, err, count;
void cutshort_at(int n, int m, int e) { at = n; mode = m; err = e; count = 0; armed = 1; }
int cutshort_off(void) { armed = 0; return count; }

static int hit(void)
{
    if (!armed)
        return 0;
    ++count;
    if (count != at && !(mode == 2 && count > at))
        return 0;
    if (mode == 3)
        _exit(77);
    errno = err;
    return 1;
}
#define REAL(name) static __typeof__(name) *real; if (!real) real = (__typeof__(name) *)dlsym(RTLD_NEXT, #name)
static int writes(int f) { return (f & (O_WRONLY | O_RDWR | O_CREAT)) != 0; }
int open(const char *p, int f, ...) { va_list a; va_start(a, f); mode_t m = va_arg(a, int); va_end(a); REAL(open); if (writes(f) && hit()) return -1; return real(p, f, m); }
int open64(const char *p, int f, ...) { va_list a; va_start(a, f); mode_t m = va_arg(a, int); va_end(a); REAL(open64); if (writes(f) && hit()) return -1; return real(p, f, m); }
int openat(int d, const char *p, int f, ...) { va_list a; va_start(a, f); mode_t m = va_arg(a, int); va_end(a); REAL(openat); if (writes(f) && hit()) return -1; return real(d, p, f, m); }
int openat64(int d, const char *p, int f, ...) { va_list a; va_start(a, f); mode_t m = va_arg(a, int); va_end(a); REAL(openat64); if (writes(f) && hit()) return -1; return real(d, p, f, m); }
ssize_t write(int fd, const void *b, size_t n) { REAL(write); if (fd > 2 && hit()) { if (mode == 1 && n > 1 && real(fd, b, n / 2) < 0) return -1; errno = err; return -1; } return real(fd, b, n); }
int fsync(int fd) { REAL(fsync); if (hit()) return -1; return real(fd); }
int fdatasync(int fd) { REAL(fdatasync); if (hit()) return -1; return real(fd); }
int ftruncate(int fd, off_t n) { REAL(ftruncate); if (hit()) return -1; return real(fd, n); }
int ftruncate64(int fd, off64_t n) { REAL(ftruncate64); if (hit()) return -1; return real(fd, n); }
int rename(const char *a, const char *b) { REAL(rename); if (hit()) return -1; return real(a, b); }
int renameat2(int d, const char *a, int e, const char *b, unsigned f) { REAL(renameat2); if (hit()) return -1; return real(d, a, e, b, f); }
int link(const char *a, const char *b) { REAL(link); if (hit()) return -1; return real(a, b); }
int linkat(int d, const char *a, int e, const char *b, int f) { REAL(linkat); if (hit()) return -1; return real(d, a, e, b, f); }
int unlink(const char *p) { REAL(unlink); if (hit()) return -1; return real(p); }
int mkdir(const char *p, mode_t m) { REAL(mkdir); if (hit()) return -1; return real(p, m); }
int chmod(const char *p, mode_t m) { REAL(chmod); if (hit()) return -1; return real(p, m); }
int fchmod(int fd, mode_t m) { REAL(fchmod); if (hit()) return -1; return real(fd, m); }
ssize_t copy_file_range(int i, off64_t *io, int o, off64_t *oo, size_t n, unsigned f) { REAL(copy_file_range); if (hit()) return -1; return real(i, io, o, oo, n, f); }
ssize_t sendfile64(int o, int i, off64_t *p, size_t n) { static ssize_t (*real)(int,int,off64_t*,size_t); if (!real) real = dlsym(RTLD_NEXT, "sendfile64"); if (hit()) return -1; return real(o, i, p, n); }
