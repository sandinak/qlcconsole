/* relief.cpp: does giving freed memory back work here, and does it show at once?
   macOS: clang++ -O2 -std=c++17 relief.cpp -o relief && ./relief
   Linux: g++ -O2 -std=c++17 relief.cpp -o relief && ./relief
   For each size: 30 MB in pieces, all but one in 200 freed, then given back. */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <unistd.h>
#if defined(__APPLE__)
#include <mach/mach.h>
#include <malloc/malloc.h>
static double mb()
{
    task_vm_info_data_t info;
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, (task_info_t)&info, &count) == KERN_SUCCESS)
        return double(info.phys_footprint) / 1048576.0;
    return -1;
}
static size_t giveBack() { return malloc_zone_pressure_relief(nullptr, 0); }
#else
#include <malloc.h>
static double mb()
{
    long pages = 0, resident = 0;
    FILE *f = fopen("/proc/self/statm", "r");
    if (f != nullptr)
    {
        if (fscanf(f, "%ld %ld", &pages, &resident) != 2)
            resident = 0;
        fclose(f);
    }
    return double(resident) * double(sysconf(_SC_PAGESIZE)) / 1048576.0;
}
static size_t giveBack() { return size_t(malloc_trim(0)); }
#endif

int main()
{
    for (size_t size : { size_t(480), size_t(5000), size_t(40000), size_t(1500000) })
    {
        const size_t n = 30u * 1048576u / size;
        std::vector<void *> v(n);
        const double start = mb();
        for (void *&p : v) { p = malloc(size); memset(p, 1, size); }
        const double full = mb();
        for (size_t i = 0; i < n; ++i)
            if (i % 200) { free(v[i]); v[i] = nullptr; }
        const double freed = mb();
        const size_t said = giveBack();
        const double after = mb();
        usleep(500000);
        printf("%7zu bytes a piece: start %.1f, all in use %.1f, freed %.1f, given back %.1f (said %zu), "
               "half a second later %.1f MB\n", size, start, full, freed, after, said, mb());
        for (void *p : v) free(p);
        giveBack();
    }
    return 0;
}
