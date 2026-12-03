#---------------------------------------------------------------------------------
# Makefile - NASIVA STORAGE (PSL1GHT)
#---------------------------------------------------------------------------------
.SUFFIXES:

ifeq ($(strip $(PSL1GHT)),)
$(error "Set environment variable PSL1GHT (contoh: /ps3dev)")
endif

include $(PSL1GHT)/ppu_rules

TARGET      := NASIVA_STORAGE
BUILD       := build
SOURCES     := source
INCLUDES    := include
DATA        :=

TITLE       := NASIVA STORAGE
APPID       := NASIVA001
CONTENTID   := UP0001-$(APPID)_00-0000000000000000
PKGFILES    := ICON0.PNG

CFLAGS      := -g -O2 -Wall -mcpu=cell $(MACHDEP) $(INCLUDE)
CXXFLAGS    := $(CFLAGS)
LDFLAGS     := $(MACHDEP) -L$(PSL1GHT)/ppu/lib -Wl,-Map,$(notdir $@).map
LIBS        := -lrsx -lgcm_sys -lsysutil -lio -lsysmodule -lm

ifneq ($(BUILD),$(notdir $(CURDIR)))

export OUTPUT   := $(CURDIR)/$(TARGET)
export LD       := $(CC)
export VPATH    := $(foreach dir,$(SOURCES),$(CURDIR)/$(dir))
export DEPSDIR  := $(CURDIR)/$(BUILD)

CFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES    := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))

export OFILES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o)
export INCLUDE := $(foreach dir,$(INCLUDES),-I$(CURDIR)/$(dir)) -I$(CURDIR)/$(BUILD) -I$(PSL1GHT)/ppu/include

.PHONY: $(BUILD) clean pkg

$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

clean:
	@rm -fr $(BUILD) $(TARGET).elf $(TARGET).self $(TARGET).pkg pkg

pkg: $(BUILD)
	@mkdir -p pkg/USRDIR
	@ppu-strip $(TARGET).elf -o pkg/USRDIR/temp.elf && sprxlinker pkg/USRDIR/temp.elf && make_self_npdrm pkg/USRDIR/temp.elf pkg/USRDIR/EBOOT.BIN $(CONTENTID) && rm -f pkg/USRDIR/temp.elf
	@cp ICON0.PNG pkg/ICON0.PNG
	@sfo.py --title "$(TITLE)" --appid "$(APPID)" -f $(PSL1GHT)/bin/sfo.xml pkg/PARAM.SFO
	@pkg.py --contentid $(CONTENTID) pkg/ $(TARGET).pkg
	@echo "============================================"
	@echo "  BERHASIL! File siap instal: $(TARGET).pkg"
	@echo "============================================"

else

DEPENDS := $(OFILES:.o=.d)

$(OUTPUT).self: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)

-include $(DEPENDS)

endif
