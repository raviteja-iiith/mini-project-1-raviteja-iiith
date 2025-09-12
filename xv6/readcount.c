#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(int argc, char *argv[])
{
    printf("Initial read byte count: %d\n", getreadcount());

    int fd = open("README", 0);
    if (fd < 0) {
        printf("Open failed\n");
        exit(1);
    }

    char buf[100];
    int n = read(fd, buf, 100);
    close(fd);

    printf("Bytes read: %d\n", n);
    printf("Read byte count after reading: %d\n", getreadcount());

    exit(0);
}
