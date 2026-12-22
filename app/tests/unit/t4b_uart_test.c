#define _DEFAULT_SOURCE
#include "src/platform/tuner/t4b_uart.h"
#include <pty.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#define CHECK(x) do { if(!(x)) { fprintf(stderr,"UART failure line %d\n",__LINE__); exit(1); } } while(0)
int main(void)
{
    int master,slave; char name[128];
    CHECK(openpty(&master,&slave,name,NULL,NULL)==0);
    close(slave);
    t4b_uart_t uart;
    CHECK(t4b_uart_open(&uart,name));
    t4b_frame_t command={.type=1,.message=0x22,.length=1,.payload={2}};
    CHECK(t4b_uart_begin(&uart,&command,0,1,0,0,0,1000));
    t4b_uart_poll(&uart,1);
    unsigned char bytes[519];
    CHECK(read(master,bytes,sizeof(bytes))==8 && bytes[1]==1 && bytes[2]==0x22);
    t4b_frame_t reply={.type=0,.message=1,.serial=uart.transaction.serial};
    size_t n=t4b_encode(bytes,sizeof(bytes),&reply);
    CHECK(write(master,bytes,3)==3);
    usleep(1000); t4b_uart_poll(&uart,2);
    CHECK(uart.transaction.status==T4B_WAITING);
    CHECK(write(master,bytes+3,n-3)==(ssize_t)n-3);
    usleep(1000); t4b_uart_poll(&uart,3);
    CHECK(uart.transaction.status==T4B_DONE && !uart.failed);
    CHECK(t4b_uart_begin(&uart,&command,0,1,0,0,4,100));
    t4b_uart_poll(&uart,5);
    CHECK(read(master,bytes,sizeof(bytes))==8);
    t4b_frame_t nak={.type=0,.message=2,.serial=uart.transaction.serial,
                     .length=1,.payload={0xfe}};
    n=t4b_encode(bytes,sizeof(bytes),&nak);
    CHECK(write(master,bytes,n)==(ssize_t)n);
    usleep(1000); t4b_uart_poll(&uart,6);
    CHECK(uart.transaction.status==T4B_NAK && !uart.failed);
    CHECK(t4b_uart_begin(&uart,&command,0,1,0,0,10,50));
    t4b_uart_cancel(&uart); t4b_uart_poll(&uart,11);
    CHECK(uart.length==0 && uart.transaction.status==T4B_IDLE);
    CHECK(!uart.failed); /* Cancelling before any write is harmless. */
    CHECK(t4b_uart_begin(&uart,&command,0,1,0,0,20,10));
    t4b_uart_poll(&uart,21);
    CHECK(read(master,bytes,sizeof(bytes))==8);
    t4b_uart_poll(&uart,30);
    CHECK(uart.failed && uart.transaction.status==T4B_TIMEOUT);
    CHECK(!t4b_uart_begin(&uart,&command,0,1,0,0,31,10));
    t4b_uart_close(&uart); CHECK(uart.fd==-1);
    CHECK(t4b_uart_open(&uart,name)); /* Pseudo-terminal stands in for a reset peer. */
    CHECK(t4b_uart_begin(&uart,&command,0,1,0,0,40,10));
    t4b_uart_poll(&uart,41);
    CHECK(read(master,bytes,sizeof(bytes))==8);
    t4b_uart_cancel(&uart);
    CHECK(uart.failed && !t4b_uart_begin(&uart,&command,0,1,0,0,42,10));
    t4b_uart_close(&uart);
    /* A reply arriving after cancellation cannot make the old operation
     * complete or authorize another command on the invalid transport. */
    CHECK(t4b_uart_open(&uart,name));
    CHECK(t4b_uart_begin(&uart,&command,0,1,0,0,50,100));
    t4b_uart_poll(&uart,51);
    CHECK(read(master,bytes,sizeof(bytes))==8);
    reply.serial=uart.transaction.serial;
    n=t4b_encode(bytes,sizeof(bytes),&reply);
    t4b_uart_cancel(&uart);
    CHECK(write(master,bytes,n)==(ssize_t)n);
    t4b_uart_poll(&uart,52);
    CHECK(uart.failed && uart.transaction.status==T4B_IDLE);
    CHECK(!t4b_uart_begin(&uart,&command,0,1,0,0,53,100));
    t4b_uart_close(&uart);
    CHECK(t4b_uart_open(&uart,name));
    CHECK(t4b_uart_begin(&uart,&command,0,1,0,0,60,100));
    t4b_uart_poll(&uart,61);
    CHECK(read(master,bytes,sizeof(bytes))==8);
    reply.serial=uart.transaction.serial;
    n=t4b_encode(bytes,sizeof(bytes),&reply);
    CHECK(write(master,bytes,n)==(ssize_t)n);
    usleep(1000); t4b_uart_poll(&uart,62);
    CHECK(uart.transaction.status==T4B_DONE && !uart.failed);
    t4b_uart_close(&uart);
    /* Losing the peer after a command is sent must not report success. */
    CHECK(t4b_uart_open(&uart,name));
    CHECK(t4b_uart_begin(&uart,&command,0,1,0,0,70,10));
    t4b_uart_poll(&uart,71);
    CHECK(read(master,bytes,sizeof(bytes))==8);
    close(master);
    t4b_uart_poll(&uart,80);
    CHECK(uart.failed && uart.transaction.status!=T4B_DONE);
    t4b_uart_close(&uart);
    puts("PASS UART pseudo-terminal: fragments, NAK, cancel, late ACK, reopen, peer loss");
    return 0;
}
