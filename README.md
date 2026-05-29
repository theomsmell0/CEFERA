# CEFERA

This repository contains the source code and simulations for the ns-3 project.

## Required Setup

To run the project correctly, follow the steps below:

### 1. Directory Adjustments
**Important:** You must review the scripts and configuration files to replace all fixed directory paths with the corresponding paths on your local machine.

### 2. Shared Memory Modules
You need to compile all shared memory modules located in the `external_modules` directory:

1.  Navigate to the `external_modules` directory.
2.  Compile the source files (`.cc`) into shared library files (`.so`).
3.  Ensure the resulting binaries remain in the `external_modules` folder for the main project to access them.

### 3. Running the Project
To start the project and run the simulations, use the following command:

```bash
python3 run_project.py
```
*(Note: Verify if the main file name is `run_project.py` or `run_python.py` according to your current structure).*

---
*Note: Compiled binaries are system-specific and are excluded from version control via `.gitignore`. Always recompile when moving to a new environment.*
