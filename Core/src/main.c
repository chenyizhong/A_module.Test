/** ***************************************************************************
 * @brief main
 * @author WUSHENGWEN
 * @date 2025-6-13
 * @version V1.0.0
 *****************************************************************************/
/* Includes ------------------------------------------------------------------*/
#include "main.h"

#define MAIN_LOG_ENABLE         1
#define LPUART_TEST_BAUDRATE    115200U
#define LPUART_TEST_PERIOD_MS   1000U

csboot_para_t Csboot_Para;
Boot_Communication_Type_e Boot_Commu_Type = UART_COMM_TYPE;

LPUART_HandleTypeDef s_lpuart_handle = {0};
static uint32_t s_lpuart_last_tick = 0U;
static const uint8_t s_lpuart_tx_data[] = {0x55U, 0xAAU, 0x01U, 0x02U, 0x03U, 0x04U};
static uint32_t s_lpuart_rx_frame_error_count = 0U;
static uint32_t s_lpuart_rx_frame_error_reported = 0U;

static void LPUART_Test_Init(void);
static void LPUART_Test_Task(void);
static void LPUART_Test_SendBytes(const uint8_t *data, uint16_t len);
static void LPUART_Test_ProcessRx(void);
static void Power_Enable_Gpio_Init(void);

void HAL_LPUART_MspInit(LPUART_HandleTypeDef *hlpuart)
{
    GPIO_InitTypeDef gpio_init = {0};

    if (hlpuart->Instance != LPUART) {
        return;
    }

    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_LPUART_CLK_ENABLE();

    gpio_init.Pin = GPIO_PIN_5;
    gpio_init.Mode = GPIO_MODE_AF;
    gpio_init.OpenDrain = GPIO_PUSHPULL;
    gpio_init.Debounce.Enable = GPIO_DEBOUNCE_DISABLE;
    gpio_init.SlewRate = GPIO_SLEW_RATE_HIGH;
    gpio_init.DrvStrength = GPIO_DRV_STRENGTH_HIGH;
    gpio_init.Pull = GPIO_PULLUP;
    gpio_init.Alternate = GPIO_AF5_LPUART_TXD;
    HAL_GPIO_Init(GPIOC, &gpio_init);

    gpio_init.Pin = GPIO_PIN_6;
    gpio_init.Pull = GPIO_PULLUP;
    gpio_init.Alternate = GPIO_AF5_LPUART_RXD;
    HAL_GPIO_Init(GPIOC, &gpio_init);
}

static void LPUART_Test_Init(void)
{
    s_lpuart_handle.Instance = LPUART;
    s_lpuart_handle.Init.ClkSel = LPUART_CLOCK_PCLK;
    s_lpuart_handle.Init.ClkDiv = LPUART_CLOCK_DIV1;
    s_lpuart_handle.Init.LowPowerMode = LPUART_MODE_NORMAL;
    s_lpuart_handle.Init.BaudRate = LPUART_TEST_BAUDRATE;
    s_lpuart_handle.Init.BaudDouble = LPUART_SCON_DBAUD;
    s_lpuart_handle.Init.HalfDuplexMode = LPUART_HALFDUPLEX_DISABLE;
    s_lpuart_handle.Init.WordLength = LPUART_WORDLENGTH_8B;
    s_lpuart_handle.Init.Parity = LPUART_PARITY_NONE;
    s_lpuart_handle.Init.Mode = LPUART_MODE_TX_RX;

    if (HAL_LPUART_Init(&s_lpuart_handle) == HAL_OK) {
        __HAL_LPUART_ENABLE_IT(&s_lpuart_handle, LPUART_IT_RXNE);
        LOG_PRINT(MAIN_LOG_ENABLE, "LPUART init ok, TX=PC5 RX=PC6 baud=%lu\r\n", LPUART_TEST_BAUDRATE);
    }
}

static void LPUART_Test_SendBytes(const uint8_t *data, uint16_t len)
{
    if ((data == NULL) || (len == 0U)) {
        return;
    }

    (void)HAL_LPUART_Transmit(&s_lpuart_handle, (uint8_t *)data, len, 100U);
}

static void LPUART_Test_Task(void)
{
    uint32_t now = HAL_GetTick();

    LPUART_Test_ProcessRx();

    if ((now - s_lpuart_last_tick) >= LPUART_TEST_PERIOD_MS) {
        s_lpuart_last_tick = now;
        LPUART_Test_SendBytes(s_lpuart_tx_data, (uint16_t)sizeof(s_lpuart_tx_data));
    }
}

static void LPUART_Test_ProcessRx(void)
{
    while (__HAL_LPUART_GET_FLAG(&s_lpuart_handle, LPUART_FLAG_RXNE)) {
        uint8_t rx_byte;

        if (__HAL_LPUART_GET_FLAG(&s_lpuart_handle, LPUART_FLAG_FE)) {
            __HAL_LPUART_CLEAR_FLAG(&s_lpuart_handle, LPUART_FLAG_FE);
            __HAL_LPUART_CLEAR_FLAG(&s_lpuart_handle, LPUART_FLAG_RXNE);
            (void)(s_lpuart_handle.Instance->SBUF & 0xFFU);
            s_lpuart_rx_frame_error_count++;
            continue;
        }

        __HAL_LPUART_CLEAR_FLAG(&s_lpuart_handle, LPUART_FLAG_RXNE);
        rx_byte = (uint8_t)(s_lpuart_handle.Instance->SBUF & 0xFFU);
        LOG_PRINT(MAIN_LOG_ENABLE, "LPUART RX: 0x%02X\r\n", rx_byte);
    }

    if (s_lpuart_rx_frame_error_reported != s_lpuart_rx_frame_error_count) {
        s_lpuart_rx_frame_error_reported = s_lpuart_rx_frame_error_count;
        LOG_PRINT(MAIN_LOG_ENABLE, "LPUART frame error count: %lu\r\n", s_lpuart_rx_frame_error_reported);
    }
}

void HAL_LPUART_ErrorCallback(LPUART_HandleTypeDef *hlpuart)
{
    if (hlpuart->Instance == LPUART) {
        LOG_PRINT(MAIN_LOG_ENABLE, "LPUART error: 0x%08lX\r\n", HAL_LPUART_GetError(hlpuart));
    }
}

static void Power_Enable_Gpio_Init(void)
{
    GPIO_InitTypeDef gpio_init = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();

    gpio_init.Mode = GPIO_MODE_OUTPUT;
    gpio_init.OpenDrain = GPIO_PUSHPULL;
    gpio_init.Debounce.Enable = GPIO_DEBOUNCE_DISABLE;
    gpio_init.SlewRate = GPIO_SLEW_RATE_HIGH;
    gpio_init.DrvStrength = GPIO_DRV_STRENGTH_HIGH;
    gpio_init.Pull = GPIO_NOPULL;

    gpio_init.Pin = GPIO_PIN_3;
    HAL_GPIO_Init(GPIOA, &gpio_init);

    gpio_init.Pin = GPIO_PIN_6;
    HAL_GPIO_Init(GPIOC, &gpio_init);

    gpio_init.Pin = GPIO_PIN_4;
    HAL_GPIO_Init(GPIOD, &gpio_init);

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_3, GPIO_PIN_SET); /* VDC_EN */
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_6, GPIO_PIN_SET); /* ACDC_EN */
    HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_SET); /* BUCK_EN */
}

int main(void)
{
    LOG_PRINT(MAIN_LOG_ENABLE, "APP Start \n");
    /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
    HAL_Init();
    HAL_ResumeTick();
    /* Configure the system clock to HIRC 24MHz*/
    SystemClock_Config();
    IwdgClock_Config();
    Iwdg_Init();
    // LPUART_Test_Init();
    Power_Enable_Gpio_Init();

    static bool is_switch = true;

    while (1)
    {
        is_switch = !is_switch;
        if (is_switch)
        {
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_3, GPIO_PIN_SET); /* VDC_EN */
            HAL_GPIO_WritePin(GPIOC, GPIO_PIN_6, GPIO_PIN_SET); /* ACDC_EN */
            HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_SET); /* BUCK_EN */
        }
        else
        {
            HAL_GPIO_WritePin(GPIOA, GPIO_PIN_3, GPIO_PIN_RESET); /* VDC_EN */
            HAL_GPIO_WritePin(GPIOC, GPIO_PIN_6, GPIO_PIN_RESET); /* ACDC_EN */
            HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_RESET); /* BUCK_EN */
        }
        // LPUART_Test_Task();
        HAL_Delay(3000);
        HAL_IWDG_Refresh(&iwdg_test);
    }
}
