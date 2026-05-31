################################################################################
# Automatically-generated file. Do not edit!
################################################################################

-include ../makefile.init

RM := rm -rf

# All of the sources participating in the build are defined here
-include sources.mk
-include src/CDD/subdir.mk
-include src/App/AirbagLogic/subdir.mk
-include src/App/AirbagDeploy/subdir.mk
-include src/App/AirbagCAN/subdir.mk
-include src/App/subdir.mk
-include generate/src/subdir.mk
-include board/subdir.mk
-include RTD/src/subdir.mk
-include Project_Settings/Startup_Code/subdir.mk
-include subdir.mk
-include objects.mk

ifneq ($(MAKECMDGOALS),clean)
ifneq ($(strip $(C_DEPS)),)
-include $(C_DEPS)
endif
endif

-include ../makefile.defs

# Add inputs and outputs from these tool invocations to the build variables 
SECONDARY_SIZE += \
Capstone.siz \


# All Target
all: Capstone.elf secondary-outputs

# Tool invocations
Capstone.elf: $(OBJS) C:/ALL_OTHER_APP/InternFPT/CapstoneProject/Project/Capstone/Project_Settings/Linker_Files/linker_flash_s32k144.ld $(USER_OBJS)
	@echo 'Building target: $@'
	@echo 'Invoking: Standard S32DS C Linker'
	arm-none-eabi-gcc -o "Capstone.elf" "@Capstone.args"  $(USER_OBJS)
	@echo 'Finished building target: $@'
	@echo ' '

Capstone.siz: Capstone.elf
	@echo 'Invoking: Standard S32DS Print Size'
	arm-none-eabi-size --format=berkeley Capstone.elf
	@echo 'Finished building: $@'
	@echo ' '

# Other Targets
clean:
	-$(RM) ./*
	-@echo ' '

secondary-outputs: $(SECONDARY_SIZE)

.PHONY: all clean dependents

-include ../makefile.targets
