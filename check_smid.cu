#include <stdio.h>
#include <cstdint>
#include <cuda_runtime.h>

// CUDA Kernel: 读取并打印 SM ID
__global__ void log_sm_id() {
    uint32_t smid;

    // 内联 PTX：读取 %smid 寄存器
    asm volatile("mov.u32 %0, %%smid;" : "=r"(smid));

    int idx = blockIdx.x * blockDim.x + threadIdx.x;

    // 只打印每个 block 的第一个线程，避免刷屏
    if (threadIdx.x == 0) {
        printf("Block %d (Thread %d) is executing on SM_ID: %u\n",
               blockIdx.x, idx, smid);
    }
}

int main() {
    int num_blocks = 16;
    int threads_per_block = 1;

    // 注意：要打印字面量 %smid，需要用 %% 转义
    printf("Launching kernel to read %%smid register...\n");
    printf("------------------------------------------------\n");

    log_sm_id<<<num_blocks, threads_per_block>>>();

    cudaError_t err = cudaDeviceSynchronize();
    if (err != cudaSuccess) {
        printf("CUDA Error: %s\n", cudaGetErrorString(err));
        return -1;
    }

    printf("------------------------------------------------\n");
    printf("Test finished. PTX register access successful.\n");
    return 0;
}
