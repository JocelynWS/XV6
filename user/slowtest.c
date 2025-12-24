#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

int main(void) {
    printf("Process %d starting...\n", getpid());
    
    // Loop nhiều lần, sleep ngắn
    for (int i = 0; i < 100; i++) {
        // Busy work - tính toán để burn CPU
        int sum = 0;
        for (int j = 0; j < 10000; j++) {
            sum += j;
        }
        
        if (i % 10 == 0) {
            printf("PID %d: iteration %d (sum=%d)\n", getpid(), i, sum);
        }
        
        sleep(1);  // Chỉ sleep 0.1 giây
    }
    
    printf("Process %d done\n", getpid());
    exit(0);
}