# Set DUET_USB_COMPONENT_ROOT in BoardConfig before including this fragment.
ifndef DUET_USB_COMPONENT_ROOT
$(error Set DUET_USB_COMPONENT_ROOT to the verified public USB component)
endif
BOARD_DUET_USB_ONLY_ADBD := true
BOARD_SEPOLICY_DIRS += $(DUET_USB_COMPONENT_ROOT)/policy
