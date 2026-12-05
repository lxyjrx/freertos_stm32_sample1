#include <stdio.h>
#include <string.h>

#include "stm32f10x.h"

/* 定义 APP 的起始地址，假设 Bootloader 占用 16KB，APP 从 0x08004000 开始 */
#define APP_START_ADDRESS   0x08004000
#define RAM_START       0x20000000
#define RAM_END         0x2000C000    // 48KB，末尾+1

typedef void (*pFunction)(void);

#define APP_ADDR    0x08004000

static void ClearNVIC_Pending(void)
{
    uint32_t i;

    /* 1. 关全局中断，防止清理过程中又被置位 */
    __disable_irq();

    /* 2. 停 SysTick 并清其挂起位（ICPR 管不到它） */
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL  = 0;
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;      /* 清 SysTick 挂起 */
    SCB->ICSR = SCB_ICSR_PENDSVCLR_Msk;      /* 清 PendSV 挂起 */

    /* 3. 清所有外设中断的使能位 + 挂起位
     *    F103HD 有 60 个可屏蔽中断，ICER/ICPR 各 2 个寄存器够用，
     *    循环 8 次是通用写法，多写的部分访问无效位不会出错 */
    for (i = 0; i < 8; i++)
    {
        NVIC->ICER[i] = 0xFFFFFFFF;   /* 写 1 清使能 */
        NVIC->ICPR[i] = 0xFFFFFFFF;   /* 写 1 清挂起 */
    }

    /* 4. 清中断优先级（可选，防止 BL 设的优先级影响 APP） */
    for (i = 0; i < 8; i++)
    {
        NVIC->IPR[i] = 0;
    }

    /* 5. 屏障：确保以上写操作全部完成再往下走 */
    __DSB();
    __ISB();
}

void JumpToApp(void)
{
    uint32_t sp = *(volatile uint32_t *)APP_ADDR;
    uint32_t pc = *(volatile uint32_t *)(APP_ADDR + 4);

    /* 校验：栈顶在 48KB RAM 内且 8 字节对齐 */
    if (sp < 0x20000000 || sp > 0x2000C000 || (sp & 7)) return;
    /* 校验：复位向量在 APP Flash 区间且是 Thumb 地址 */
    if (pc < APP_ADDR || pc > 0x08040000 || !(pc & 1)) return;

    ClearNVIC_Pending();          /* ← 清场 */

    SCB->VTOR = APP_ADDR;         /* 重设向量表 */
    __set_MSP(sp);                /* 切栈 */
    __set_CONTROL(0);             /* 特权级 + MSP */

    ((void (*)(void))pc)();       /* 跳转 */
}


int main(void)
{
	printf("bootloader runs(已启动)!!!\n");

	//JumpToApp();

	return 0;
}


