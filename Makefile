#
# Makefile for ft_shield - Professional reverse shell trojan
#
# This Makefile implements standard make targets:
# - all: Compile the project
# - clean: Remove object files
# - fclean: Remove object files and executable
# - re: Rebuild from scratch
#
# Compilation uses best practices:
# - Separate compilation (object files)
# - Security flags (-Wall, -Wextra, -Werror)
# - Optimization and debugging symbols
# - Dependency tracking for efficient rebuilds
#

# ============================================================================
# VARIABLES
# ============================================================================

# Project name and version
PROJECT_NAME	= ft_shield
VERSION			= 1.0

# Directories
SRC_DIR			= src
OBJ_DIR			= obj
INC_DIR			= include
BIN_DIR			= .

# Source and object files
SRC_FILES		= main.c \
				  ft_shield_install.c \
				  ft_shield_daemon.c \
				  ft_shield_auth.c \
				  ft_shield_shell.c \
				  ft_shield_utils.c

SOURCES			= $(addprefix $(SRC_DIR)/, $(SRC_FILES))
OBJECTS			= $(addprefix $(OBJ_DIR)/, $(SRC_FILES:.c=.o))
TARGET			= $(BIN_DIR)/$(PROJECT_NAME)

# Compiler and flags
CC				= gcc
CFLAGS			= -Wall -Wextra -Werror -Os -s -I$(INC_DIR)
LDFLAGS			=

# ============================================================================
# PHONY TARGETS
# ============================================================================

.PHONY: all clean fclean re help

# ============================================================================
# DEFAULT TARGET
# ============================================================================

all: $(TARGET)

# ============================================================================
# BUILD RULES
# ============================================================================

# Create object directory if it doesn't exist
$(OBJ_DIR):
	@mkdir -p $(OBJ_DIR)

# Compile individual source files to object files
$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c | $(OBJ_DIR)
	@echo "[CC] Compiling $<..."
	@$(CC) $(CFLAGS) -c $< -o $@

# Link object files to create executable
$(TARGET): $(OBJECTS)
	@echo "[LD] Linking $(TARGET)..."
	@$(CC) $(OBJECTS) $(LDFLAGS) -o $(TARGET)
	@echo "[OK] Build complete: $(TARGET)"
	@chmod +x $(TARGET)
	@-upx --best $(TARGET) 2>/dev/null || true

# ============================================================================
# CLEANING RULES
# ============================================================================

# Remove object files
clean:
	@echo "[CLEAN] Removing object files..."
	@rm -rf $(OBJ_DIR)

# Remove object files and executable
fclean: clean
	@echo "[FCLEAN] Removing executable..."
	@rm -f $(TARGET)

# Rebuild from scratch
re: fclean all

# ============================================================================
# HELP TARGET
# ============================================================================

help:
	@echo "$(PROJECT_NAME) v$(VERSION) - Make targets:"
	@echo ""
	@echo "  make all     - Compile the project (default)"
	@echo "  make clean   - Remove object files"
	@echo "  make fclean  - Remove object files and executable"
	@echo "  make re      - Rebuild from scratch"
	@echo "  make help    - Display this help message"
	@echo ""
	@echo "Requirements:"
	@echo "  - GCC compiler"
	@echo "  - Linux operating system with fork/chdir/setsid support"

# ============================================================================
# INFO TARGET
# ============================================================================

info:
	@echo "$(PROJECT_NAME) v$(VERSION) - Project Information"
	@echo ""
	@echo "Source files:"
	@echo "  $(SOURCES)"
	@echo ""
	@echo "Compiler: $(CC)"
	@echo "Flags: $(CFLAGS)"
	@echo "Linker flags: $(LDFLAGS)"
	@echo ""
	@echo "Target: $(TARGET)"
	@echo "Object directory: $(OBJ_DIR)"

.PHONY: info
