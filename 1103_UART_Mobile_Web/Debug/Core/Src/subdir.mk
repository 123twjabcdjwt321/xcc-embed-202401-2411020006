################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (14.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Core/Src/dht11.c \
../Core/Src/gpio.c \
../Core/Src/lcd.c \
../Core/Src/lcd_zi_ku.c \
../Core/Src/main.c \
../Core/Src/shi_zhong.c \
../Core/Src/shijian_tongbu.c \
../Core/Src/shu_ma_guan.c \
../Core/Src/stm32f4xx_hal_msp.c \
../Core/Src/stm32f4xx_it.c \
../Core/Src/syscalls.c \
../Core/Src/sysmem.c \
../Core/Src/system_stm32f4xx.c \
../Core/Src/tim.c \
../Core/Src/ui.c \
../Core/Src/usart.c \
../Core/Src/xiaoxi.c 

OBJS += \
./Core/Src/dht11.o \
./Core/Src/gpio.o \
./Core/Src/lcd.o \
./Core/Src/lcd_zi_ku.o \
./Core/Src/main.o \
./Core/Src/shi_zhong.o \
./Core/Src/shijian_tongbu.o \
./Core/Src/shu_ma_guan.o \
./Core/Src/stm32f4xx_hal_msp.o \
./Core/Src/stm32f4xx_it.o \
./Core/Src/syscalls.o \
./Core/Src/sysmem.o \
./Core/Src/system_stm32f4xx.o \
./Core/Src/tim.o \
./Core/Src/ui.o \
./Core/Src/usart.o \
./Core/Src/xiaoxi.o 

C_DEPS += \
./Core/Src/dht11.d \
./Core/Src/gpio.d \
./Core/Src/lcd.d \
./Core/Src/lcd_zi_ku.d \
./Core/Src/main.d \
./Core/Src/shi_zhong.d \
./Core/Src/shijian_tongbu.d \
./Core/Src/shu_ma_guan.d \
./Core/Src/stm32f4xx_hal_msp.d \
./Core/Src/stm32f4xx_it.d \
./Core/Src/syscalls.d \
./Core/Src/sysmem.d \
./Core/Src/system_stm32f4xx.d \
./Core/Src/tim.d \
./Core/Src/ui.d \
./Core/Src/usart.d \
./Core/Src/xiaoxi.d 


# Each subdirectory must supply rules for building sources it contributes
Core/Src/%.o Core/Src/%.su Core/Src/%.cyclo: ../Core/Src/%.c Core/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F407xx -c -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Core-2f-Src

clean-Core-2f-Src:
	-$(RM) ./Core/Src/dht11.cyclo ./Core/Src/dht11.d ./Core/Src/dht11.o ./Core/Src/dht11.su ./Core/Src/gpio.cyclo ./Core/Src/gpio.d ./Core/Src/gpio.o ./Core/Src/gpio.su ./Core/Src/lcd.cyclo ./Core/Src/lcd.d ./Core/Src/lcd.o ./Core/Src/lcd.su ./Core/Src/lcd_zi_ku.cyclo ./Core/Src/lcd_zi_ku.d ./Core/Src/lcd_zi_ku.o ./Core/Src/lcd_zi_ku.su ./Core/Src/main.cyclo ./Core/Src/main.d ./Core/Src/main.o ./Core/Src/main.su ./Core/Src/shi_zhong.cyclo ./Core/Src/shi_zhong.d ./Core/Src/shi_zhong.o ./Core/Src/shi_zhong.su ./Core/Src/shijian_tongbu.cyclo ./Core/Src/shijian_tongbu.d ./Core/Src/shijian_tongbu.o ./Core/Src/shijian_tongbu.su ./Core/Src/shu_ma_guan.cyclo ./Core/Src/shu_ma_guan.d ./Core/Src/shu_ma_guan.o ./Core/Src/shu_ma_guan.su ./Core/Src/stm32f4xx_hal_msp.cyclo ./Core/Src/stm32f4xx_hal_msp.d ./Core/Src/stm32f4xx_hal_msp.o ./Core/Src/stm32f4xx_hal_msp.su ./Core/Src/stm32f4xx_it.cyclo ./Core/Src/stm32f4xx_it.d ./Core/Src/stm32f4xx_it.o ./Core/Src/stm32f4xx_it.su ./Core/Src/syscalls.cyclo ./Core/Src/syscalls.d ./Core/Src/syscalls.o ./Core/Src/syscalls.su ./Core/Src/sysmem.cyclo ./Core/Src/sysmem.d ./Core/Src/sysmem.o ./Core/Src/sysmem.su ./Core/Src/system_stm32f4xx.cyclo ./Core/Src/system_stm32f4xx.d ./Core/Src/system_stm32f4xx.o ./Core/Src/system_stm32f4xx.su ./Core/Src/tim.cyclo ./Core/Src/tim.d ./Core/Src/tim.o ./Core/Src/tim.su ./Core/Src/ui.cyclo ./Core/Src/ui.d ./Core/Src/ui.o ./Core/Src/ui.su ./Core/Src/usart.cyclo ./Core/Src/usart.d ./Core/Src/usart.o ./Core/Src/usart.su ./Core/Src/xiaoxi.cyclo ./Core/Src/xiaoxi.d ./Core/Src/xiaoxi.o ./Core/Src/xiaoxi.su

.PHONY: clean-Core-2f-Src

