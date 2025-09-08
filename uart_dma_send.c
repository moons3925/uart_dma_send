/*
 * The MIT License (MIT)
 *
 * Copyright (c) 2019 Ha Thach (tinyusb.org)
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 *
 */

#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/uart.h"
#include "hardware/dma.h"

#define UART_ID uart0
#define BAUD_RATE 1200

#define UART_TX_PIN 0
#define UART_RX_PIN 1

#define LED_PIN 25

#define PULSE_PIN 2
#define DMA_PIN 3

void uart_dma_init(uart_inst_t *uart);
void next_work();

const char send_msg[] = "0123456789abcdefghij0123456789ABCDEFGHIJ0123456789\n";

const int len = sizeof(send_msg) / sizeof(char) - 1;

int dma_ch;
bool dma_enabled = false;
bool timer_arrived = false;

bool repeating_timer_callback(struct repeating_timer *t) {
	static int sw = 0;
	
	if (sw) {
	    gpio_put(LED_PIN, 1);
	    gpio_put(DMA_PIN, 1);
		dma_enabled = true;
	} else {
	    gpio_put(LED_PIN, 0);
	    gpio_put(DMA_PIN, 0);
		dma_enabled = false;
	}
	sw ^= 1;
	timer_arrived = true;
    return true;
}

int main()
{
    stdio_init_all();

    uart_init(UART_ID, BAUD_RATE);
	uart_set_format(UART_ID, 8, 1, UART_PARITY_NONE);

	uart_set_fifo_enabled (UART_ID, false);	// FiFoを無効にする

	gpio_set_function(UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(UART_RX_PIN, GPIO_FUNC_UART);

    uart_dma_init(UART_ID);

	gpio_init(LED_PIN);
	gpio_init(PULSE_PIN);
	gpio_init(DMA_PIN);

    gpio_set_dir(LED_PIN, GPIO_OUT);
    gpio_set_dir(PULSE_PIN, GPIO_OUT);
    gpio_set_dir(DMA_PIN, GPIO_OUT);
    
    uart_puts(UART_ID, send_msg);
    
    struct repeating_timer timer;
    add_repeating_timer_ms(-1000, repeating_timer_callback, NULL, &timer);
    
    while (true) {
		if (timer_arrived) {
			timer_arrived = false;
			if (dma_enabled) {
		        dma_channel_set_read_addr(dma_ch, send_msg, true);
				next_work();
			} else {
		        uart_puts(UART_ID, send_msg);
				next_work();
			}
		}
    }
}

void uart_dma_init(uart_inst_t *uart) {

	// 空いているDMAチャンネルを使う
    dma_ch = dma_claim_unused_channel(true);

	// 指定したDMAチャンネルのデフォルト設定を取得する
    dma_channel_config c = dma_channel_get_default_config(dma_ch);

	// データ長の設定（8ビット）
    channel_config_set_transfer_data_size(&c, DMA_SIZE_8);

	// DMA転送のトリガーになるDREQ信号を設定する
	// UARTの送信が可能になるたびにDMA転送が自動的にトリガーされる
    channel_config_set_dreq(&c, uart_get_dreq_num(uart, true));

	// 読む側のアドレスを転送する毎にインクリメントする
    channel_config_set_read_increment(&c, true);

	// 書く側は（UARTのデータレジスタ固定だから）インクリメントしない
    channel_config_set_write_increment(&c, false);

    dma_channel_configure(
		dma_ch,						// DMAチャンネル
		&c,						// 設定用構造体
		&uart_get_hw(uart)->dr, // write address
	    send_msg,				// read address
	    len, 					// データ長
    	false					// 転送を開始しない
	);

}

// 次の仕事 : 100msec幅のハイのパルスを3つ生成する
void next_work() {

    gpio_put(PULSE_PIN, 1);
    sleep_ms(100);
    gpio_put(PULSE_PIN, 0);
    sleep_ms(100);
    gpio_put(PULSE_PIN, 1);
    sleep_ms(100);
    gpio_put(PULSE_PIN, 0);
    sleep_ms(100);
    gpio_put(PULSE_PIN, 1);
    sleep_ms(100);
    gpio_put(PULSE_PIN, 0);
    sleep_ms(100);

}
