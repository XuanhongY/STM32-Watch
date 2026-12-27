#include "W25QXX.h"
#include "spi.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"failed at line %d\n",__LINE__); exit(1); } } while (0)
SPI_HandleTypeDef hspi2;
GPIO_TypeDef port_b;
static unsigned transactions, calls, phase, fail_at, irq;
static bool selected;
static uint8_t opcode, sr, buffer[65537];
static uint32_t id = W25QXX_ID, next_address;
static HAL_StatusTypeDef fault = HAL_ERROR;
static unsigned expected_register;
static uint8_t commands[] = {0,0x05,0x35,0x15};
/* Host-only wire trace, sized for the 65537-byte test plus command phases. */
static struct {
    uint8_t mosi[68000], miso[68000], edges[1100];
    uint16_t lengths[1100];
    HAL_StatusTypeDef results[1100];
    size_t bytes, transfers, edge_count;
} trace;

uint32_t __get_IPSR(void) { return irq; }
uint32_t HAL_GetTick(void) { return 0; }

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState level)
{
    CHECK(port == GPIOB && pin == GPIO_PIN_12);
    CHECK(selected == (level == GPIO_PIN_SET));
    CHECK(trace.edge_count < sizeof trace.edges);
    trace.edges[trace.edge_count++] = (uint8_t)level;
    selected = !selected;
    if (selected) { ++transactions; phase = 0; }
}

HAL_StatusTypeDef HAL_SPI_TransmitReceive(SPI_HandleTypeDef *spi, const uint8_t *tx, uint8_t *rx,
                                         uint16_t n, uint32_t timeout)
{
    CHECK(selected && spi == &hspi2 && n && timeout && timeout <= 20);
    CHECK(trace.transfers < sizeof trace.lengths / sizeof trace.lengths[0]);
    CHECK(n <= sizeof trace.mosi - trace.bytes);
    size_t offset = trace.bytes;
    trace.bytes += n;
    memcpy(trace.mosi + offset, tx, n);
    trace.lengths[trace.transfers] = n;
    trace.results[trace.transfers++] = ++calls == fail_at ? fault : HAL_OK;
    if (calls == fail_at) return fault;
    if (phase++ == 0) {
        opcode = tx[0];
        if (opcode == 0x03) {
            CHECK(n == 4 && (((uint32_t)tx[1]<<16) | ((uint32_t)tx[2]<<8) | tx[3]) == next_address);
        } else {
            CHECK(n == 1 && (opcode == 0x9F || opcode == commands[expected_register]));
        }
        memset(rx,0xAB,n);
    } else {
        for (unsigned i=0; i<n; ++i) CHECK(tx[i] == 0xFF);
        if (opcode == 0x9F) {
            CHECK(n == 3);
            rx[0]=(uint8_t)(id>>16); rx[1]=(uint8_t)(id>>8); rx[2]=(uint8_t)id;
        } else if (opcode == 3) {
            CHECK(n <= 256);
            for (unsigned i=0; i<n; ++i) rx[i]=(uint8_t)next_address++;
        } else {
            CHECK(n == 1);
            rx[0]=sr;
        }
    }
    memcpy(trace.miso + offset, rx, n);
    return HAL_OK;
}

int main(int argc, char **argv)
{
    CHECK(argc == 2);
    int test=atoi(argv[1]);
    uint8_t value=0;
    bool busy=false;
    uint32_t got=0, address=0;
    size_t length=1;
    expected_register=1;
    if (test <= 4) {
        if (test==2) id=0xffffff;
        if (test==3) id=0;
        if (test==4) id=0xef4017;
        CHECK(W25QXX_Init() == (test==1 ? W25QXX_OK : W25QXX_ERROR_DEVICE));
        CHECK(W25QXX_GetInfo()->jedec_id==id && W25QXX_GetInfo()->recognized==(test==1));
    } else if (test==5) {
        CHECK(W25QXX_ReadJEDECID(&got)==W25QXX_OK && got==id);
    } else if (test<=8) {
        expected_register=(unsigned)test-5;
        sr=0xA6;
        CHECK(W25QXX_ReadStatus(expected_register,&value)==W25QXX_OK && value==sr);
    } else if (test<=10) {
        sr=(test==9);
        CHECK(W25QXX_IsBusy(&busy)==W25QXX_OK && busy==(test==9));
    } else if (test==33) {
        fail_at=2;
        busy=true;
        CHECK(W25QXX_IsBusy(&busy)==W25QXX_ERROR_SPI && busy);
    } else if (test==34) {
        CHECK(W25QXX_Init()==W25QXX_OK);
        id=0x124018;
        CHECK(W25QXX_Init()==W25QXX_ERROR_DEVICE && !W25QXX_GetInfo()->recognized);
        CHECK(W25QXX_GetInfo()->jedec_id==id);
        CHECK(W25QXX_Read(0,buffer,1)==W25QXX_ERROR_DEVICE && transactions==2);
    } else if (test==35) {
        CHECK(W25QXX_ReadJEDECID(NULL)==W25QXX_ERROR_PARAM);
        CHECK(W25QXX_ReadStatus(1,NULL)==W25QXX_ERROR_PARAM);
        CHECK(W25QXX_IsBusy(NULL)==W25QXX_ERROR_PARAM);
        CHECK(!calls && !transactions);
    } else if (test==29 || test==31) {
        irq=(test==31);
        CHECK(W25QXX_ReadStatus(test==29?4:1,&value)==W25QXX_ERROR_PARAM);
        CHECK(!calls && !transactions);
    } else {
        CHECK(W25QXX_Init()==W25QXX_OK);
        calls=transactions=0;
        if (test==12 || test==13) address=0x123456;
        if (test==14 || test==15) address=0xffffff;
        if (test==15) length=2;
        if (test==16) address=0x1000000;
        if (test==17) { address=1; length=SIZE_MAX; }
        if (test==19) length=0;
        if (test==20 || test==21) { address=test==20?255:4095; length=3; }
        if (test==22) length=sizeof buffer;
        if (test==30) length=513;
        if (test>=23 && test<=26) {
            fail_at=test==23?3:4;
            fault=test==25?HAL_TIMEOUT:test==26?HAL_BUSY:HAL_ERROR;
        }
        if (test==28) { length=300; fail_at=8; }
        if (test==32) sr=1;
        next_address=address;
        W25QXX_Result result=W25QXX_Read(address,test==18 || test==19?NULL:buffer,length);
        if (test>=15 && test<=19) {
            CHECK(result==(test==19?W25QXX_OK:test==18?W25QXX_ERROR_PARAM:W25QXX_ERROR_RANGE));
            CHECK(!calls && !transactions);
        } else if (fail_at) {
            CHECK(calls==fail_at && W25QXX_GetInfo()->last_hal_error==fault);
            CHECK(result==(fault==HAL_TIMEOUT?W25QXX_ERROR_TIMEOUT:fault==HAL_BUSY?W25QXX_ERROR_BUS_BUSY:W25QXX_ERROR_SPI));
        } else if (test==32) {
            CHECK(result==W25QXX_ERROR_BUSY && transactions==1);
        } else {
            CHECK(result==W25QXX_OK && transactions==2*((length+255)/256));
            for (size_t i=0;i<length;++i) CHECK(buffer[i]==(uint8_t)(address+i));
            if (test==27) {
                const uint8_t expected_mosi[] = {0x9F, 0xFF, 0xFF, 0xFF, 0x05, 0xFF, 0x03, 0, 0, 0, 0xFF};
                const uint16_t expected_lengths[] = {1, 3, 1, 1, 4, 1};
                CHECK(trace.bytes==sizeof expected_mosi);
                CHECK(memcmp(trace.mosi,expected_mosi,sizeof expected_mosi)==0);
                CHECK(trace.transfers==sizeof expected_lengths / sizeof expected_lengths[0]);
                CHECK(memcmp(trace.lengths,expected_lengths,sizeof expected_lengths)==0);
                CHECK(trace.edge_count==6);
                for (size_t i=0; i<trace.edge_count; ++i)
                    CHECK(trace.edges[i]==(i%2==0 ? GPIO_PIN_RESET : GPIO_PIN_SET));
            }
        }
    }
    CHECK(!selected);
    return 0;
}
