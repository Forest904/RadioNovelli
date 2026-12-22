/* Offline conditional reproducer, NOT evidence that the live tuner sends
 * startup ACKs. A PTY injects a serial-0 ACK before the first Reset TX.
 * Build with the production UART/frame/transaction sources; no GPIO access. */
#define _DEFAULT_SOURCE
#include "src/platform/tuner/t4b_uart.h"
#include <assert.h>
#include <pty.h>
#include <stdio.h>
#include <unistd.h>

static void scenario(int queued,int flush_before_reset)
{
    int master,slave; char name[128];
    assert(openpty(&master,&slave,name,NULL,NULL)==0);
    t4b_uart_t uart;
    assert(t4b_uart_open(&uart,name));
    const unsigned char ack[]={0xfe,0,1,0,0,0,0xfd};
    if(queued) {
        assert(write(master,ack,sizeof(ack))==(ssize_t)sizeof(ack));
        /* Ensure delivery to the slave queue before beginning the command. */
        usleep(20000);
    }
    if(flush_before_reset) t4b_uart_cancel(&uart);
    if(queued==2) {
        /* An old response arriving AFTER an idle flush remains indistinguishable. */
        assert(write(master,ack,sizeof(ack))==(ssize_t)sizeof(ack));
        usleep(20000);
    }
    t4b_frame_t reset={.type=0,.message=1,.length=1,.payload={0}};
    assert(t4b_uart_begin(&uart,&reset,0,1,0,0,0,4000));
    t4b_uart_poll(&uart,1);
    unsigned char tx[8];
    assert(read(master,tx,sizeof(tx))==(ssize_t)sizeof(tx));
    assert(tx[0]==0xfe && tx[1]==0 && tx[2]==1 && tx[3]==0 && tx[6]==0 && tx[7]==0xfd);
    if(queued && (!flush_before_reset || queued==2)) {
        assert(uart.transaction.status==T4B_DONE);
        puts("REPRODUCED: pre-TX serial-0 ACK satisfies first Reset without any post-TX reply");
    } else {
        assert(uart.transaction.status==T4B_WAITING);
        assert(write(master,ack,sizeof(ack))==(ssize_t)sizeof(ack));
        for(unsigned i=2;i<100 && uart.transaction.status==T4B_WAITING;i++) {
            usleep(1000); t4b_uart_poll(&uart,i);
        }
        assert(uart.transaction.status==T4B_DONE);
        puts(flush_before_reset?"CONTROL: idle flush discards queued ACK; fresh reply required":
                                "CONTROL: empty startup queue requires fresh reply");
    }
    t4b_uart_close(&uart); close(slave); close(master);
}
int main(void)
{
    alarm(5);
    scenario(1,0); scenario(0,0); scenario(1,1); scenario(2,1);
    puts("SYNTHETIC INPUT ONLY: live startup bytes and DAB causality remain unproven");
    return 0;
}
