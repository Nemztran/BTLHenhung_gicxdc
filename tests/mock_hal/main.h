#ifndef MOCK_MAIN_H
#define MOCK_MAIN_H

#include <stdint.h>
#include <stddef.h>

typedef enum
{
    HAL_OK = 0x00U,
    HAL_ERROR = 0x01U,
    HAL_BUSY = 0x02U,
    HAL_TIMEOUT = 0x03U
} HAL_StatusTypeDef;

typedef enum
{
    GPIO_PIN_RESET = 0U,
    GPIO_PIN_SET = 1U
} GPIO_PinState;

typedef struct { int dummy; } GPIO_TypeDef;
typedef struct { int dummy; } I2C_HandleTypeDef;
typedef struct { int dummy; } SPI_HandleTypeDef;
typedef struct { int dummy; } UART_HandleTypeDef;

#define HAL_I2C_ERROR_NONE      0x00000000U
#define HAL_I2C_ERROR_AF        0x00000004U
#define I2C_MEMADD_SIZE_8BIT    0x00000001U
#define I2C_ANALOGFILTER_ENABLE 0x00000000U

#define GPIO_PIN_0  ((uint16_t)0x0001U)
#define GPIO_PIN_3  ((uint16_t)0x0008U)
#define GPIO_PIN_4  ((uint16_t)0x0010U)
#define GPIO_PIN_13 ((uint16_t)0x2000U)
#define GPIO_PIN_14 ((uint16_t)0x4000U)

extern GPIO_TypeDef MOCK_GPIOA;
extern GPIO_TypeDef MOCK_GPIOE;
extern GPIO_TypeDef MOCK_GPIOG;

#define RC522_RST_Pin       GPIO_PIN_3
#define RC522_RST_GPIO_Port (&MOCK_GPIOE)
#define RC522_CS_Pin        GPIO_PIN_4
#define RC522_CS_GPIO_Port  (&MOCK_GPIOE)
#define B1_USER_Pin         GPIO_PIN_0
#define B1_USER_GPIO_Port   (&MOCK_GPIOA)
#define LED_GREEN_Pin       GPIO_PIN_13
#define LED_GREEN_GPIO_Port (&MOCK_GPIOG)
#define LED_RED_Pin         GPIO_PIN_14
#define LED_RED_GPIO_Port   (&MOCK_GPIOG)

void HAL_Delay(uint32_t Delay);
uint32_t HAL_GetTick(void);

HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef HAL_I2C_DeInit(I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef HAL_I2CEx_ConfigAnalogFilter(I2C_HandleTypeDef *hi2c, uint32_t AnalogFilter);
HAL_StatusTypeDef HAL_I2CEx_ConfigDigitalFilter(I2C_HandleTypeDef *hi2c, uint32_t DigitalFilter);
HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *hi2c,
                                        uint16_t DevAddress,
                                        uint32_t Trials,
                                        uint32_t Timeout);
HAL_StatusTypeDef HAL_I2C_Mem_Read(I2C_HandleTypeDef *hi2c,
                                   uint16_t DevAddress,
                                   uint16_t MemAddress,
                                   uint16_t MemAddSize,
                                   uint8_t *pData,
                                   uint16_t Size,
                                   uint32_t Timeout);
HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef *hi2c,
                                    uint16_t DevAddress,
                                    uint16_t MemAddress,
                                    uint16_t MemAddSize,
                                    uint8_t *pData,
                                    uint16_t Size,
                                    uint32_t Timeout);
uint32_t HAL_I2C_GetError(I2C_HandleTypeDef *hi2c);

HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *hspi,
                                   uint8_t *pData,
                                   uint16_t Size,
                                   uint32_t Timeout);
HAL_StatusTypeDef HAL_SPI_TransmitReceive(SPI_HandleTypeDef *hspi,
                                          uint8_t *pTxData,
                                          uint8_t *pRxData,
                                          uint16_t Size,
                                          uint32_t Timeout);

void HAL_GPIO_WritePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin, GPIO_PinState PinState);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin);

HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *huart,
                                    uint8_t *pData,
                                    uint16_t Size,
                                    uint32_t Timeout);

#endif /* MOCK_MAIN_H */
