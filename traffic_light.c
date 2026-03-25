#include <stdio.h>
#include <stdint.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#define BLOCK_SIZE 4096
#define GPIO_BASE  0x3F200000  // Adjust for your board

// NS lights
#define PIN_NS_RED      17
#define PIN_NS_YELLOW   27
#define PIN_NS_GREEN    22
// EW lights
#define PIN_EW_RED       5
#define PIN_EW_YELLOW    6
#define PIN_EW_GREEN    13
// Pedestrian lights
#define PIN_PED_WALK    19
#define PIN_PED_STOP    26
// Emergency
#define PIN_EMERGENCY   21
// Sensors
#define PIN_SENSOR_NS   24
#define PIN_SENSOR_EW   25
// Buttons
#define PIN_BTN_PED     16
#define PIN_BTN_EMRG    20

static volatile uint32_t *gpio;

// GPIO helper macros and functions
#define GPFSEL_REG(p)  ((p)/10)
#define GPFSEL_SHIFT(p) (((p)%10)*3)
#define GPIO_BIT(p)    (1u << ((p)%32))
#define GPSET_REG(p)   (7 + (p)/32)
#define GPCLR_REG(p)   (10 + (p)/32)
#define GPLEV_REG(p)   (13 + (p)/32)

static void gpio_set_output(int p) {
    int r = GPFSEL_REG(p), s = GPFSEL_SHIFT(p);
    uint32_t v = gpio[r]; 
    v &= ~(7u<<s); 
    v |= (1u<<s); 
    gpio[r] = v;
}

static void gpio_set_input(int p) {
    int r = GPFSEL_REG(p), s = GPFSEL_SHIFT(p);
    uint32_t v = gpio[r]; 
    v &= ~(7u<<s); 
    gpio[r] = v;
}

static void gpio_pullup(int p) {
    int r = 57 + p/16, s = (p%16)*2;
    uint32_t v = gpio[r]; 
    v &= ~(3u<<s); 
    v |= (1u<<s); 
    gpio[r] = v;
}

static void gpio_high(int p) { gpio[GPSET_REG(p)] = GPIO_BIT(p); }
static void gpio_low(int p)  { gpio[GPCLR_REG(p)] = GPIO_BIT(p); }
static int gpio_read(int p)  { return (gpio[GPLEV_REG(p)] & GPIO_BIT(p)) ? 1 : 0; }

int mem_fd;
void *gpio_map;

void init_gpio() {
    // Open /dev/mem
    if ((mem_fd = open("/dev/mem", O_RDWR | O_SYNC)) < 0) {
        perror("open");
        return;
    }

    // Map GPIO
    gpio_map = mmap(
        NULL, 
        BLOCK_SIZE, 
        PROT_READ | PROT_WRITE, 
        MAP_SHARED, 
        mem_fd, 
        GPIO_BASE
    );

    if (gpio_map == MAP_FAILED) {
        perror("mmap");
        return;
    }

    gpio = (volatile uint32_t *)gpio_map;

    // Set output pins for traffic lights
    gpio_set_output(PIN_NS_RED);
    gpio_set_output(PIN_NS_YELLOW);
    gpio_set_output(PIN_NS_GREEN);

    gpio_set_output(PIN_EW_RED);
    gpio_set_output(PIN_EW_YELLOW);
    gpio_set_output(PIN_EW_GREEN);

    gpio_set_output(PIN_PED_WALK);
    gpio_set_output(PIN_PED_STOP);

    gpio_set_output(PIN_EMERGENCY);

    // Set input pins for sensors and buttons
    gpio_set_input(PIN_SENSOR_NS);
    gpio_set_input(PIN_SENSOR_EW);

    gpio_set_input(PIN_BTN_PED);
    gpio_set_input(PIN_BTN_EMRG);

    // Enable pull-ups for buttons
    gpio_pullup(PIN_BTN_PED);
    gpio_pullup(PIN_BTN_EMRG);
}

int main() {
    // Initialize GPIO pins
    init_gpio();

    while (1) {
        // --- NS Green, EW Red ---
        gpio_high(PIN_NS_GREEN);
        gpio_low(PIN_NS_RED);
        gpio_low(PIN_NS_YELLOW);

        gpio_high(PIN_EW_RED);
        gpio_low(PIN_EW_GREEN);
        gpio_low(PIN_EW_YELLOW);

        sleep(5);  // Green duration

        // --- NS Yellow ---
        gpio_low(PIN_NS_GREEN);
        gpio_high(PIN_NS_YELLOW);
        sleep(2);  // Yellow duration
        gpio_low(PIN_NS_YELLOW);

        // --- EW Green, NS Red ---
        gpio_high(PIN_EW_GREEN);
        gpio_low(PIN_EW_RED);
        gpio_low(PIN_EW_YELLOW);

        gpio_high(PIN_NS_RED);
        sleep(5);  // Green duration

        // --- EW Yellow ---
        gpio_low(PIN_EW_GREEN);
        gpio_high(PIN_EW_YELLOW);
        sleep(2);  // Yellow duration
        gpio_low(PIN_EW_YELLOW);

        // --- Pedestrian button ---
        if (gpio_read(PIN_BTN_PED)) {
            gpio_high(PIN_PED_WALK);
            gpio_low(PIN_PED_STOP);
            sleep(5); // Walk duration
            gpio_low(PIN_PED_WALK);
            gpio_high(PIN_PED_STOP);
        }

        // --- Emergency button ---
        if (gpio_read(PIN_BTN_EMRG)) {
            gpio_high(PIN_NS_RED);
            gpio_high(PIN_EW_RED);
            sleep(1);
            gpio_low(PIN_NS_RED);
            gpio_low(PIN_EW_RED);
            sleep(1);
        }
    }

    return 0;
}