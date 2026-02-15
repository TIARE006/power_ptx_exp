#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include <iostream>
#include <vector>
#include <algorithm>
#include <numeric>

static inline int64_t now_ns() {
    timespec ts{};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return int64_t(ts.tv_sec)*1000000000LL + ts.tv_nsec;
}

int main() {
    const char* dev = "/dev/i2c-1";
    int fd = open(dev, O_RDWR);
    if (fd < 0) {
        std::cerr << "open failed\n";
        return 1;
    }

    // 设置一个不存在的地址
    ioctl(fd, I2C_SLAVE, 0x40);

    std::vector<int64_t> times;
    for(int i=0;i<5000;i++){
        int64_t t0 = now_ns();

        // 发送一个简单 read
        uint8_t buf[2];
        read(fd, buf, 2);

        int64_t t1 = now_ns();
        times.push_back((t1-t0)/1000);
    }

    close(fd);

    std::sort(times.begin(), times.end());
    std::cout << "mean: "
              << std::accumulate(times.begin(), times.end(),0.0)/times.size()
              << " us\n";
    std::cout << "p99: " << times[int(times.size()*0.99)] << " us\n";
    std::cout << "max: " << times.back() << " us\n";
}

