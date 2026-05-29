import json
import socket
import random
import time
from collections import defaultdict
import os
import sys
import importlib


BASE_DIR = os.path.dirname(os.path.abspath(__file__))
SHARED_MEM_DIR = os.path.abspath(os.path.join(BASE_DIR, "..", "shared_memory"))

if SHARED_MEM_DIR not in sys.path:
    sys.path.insert(0, SHARED_MEM_DIR)


print("\nInitial parameters created and shared...\n")

# Imports dependentes de shared_memory
import shared_read_dr2
import shared_read_cmd2
import shared_write_cmd2

# --------------------------------------------------
# Call the read_shared_dr() function to retrieve delivery_ratios and commands
# delivery_ratios = shared_read_dr2.read_shared_dr()

command = "netrun"

def check_command_loop():
    while True:
        commands = shared_read_cmd2.read_shared_cmd()

        if commands != "netend":
            print("Warning: Last network simulation did not successfully complete!\n")
            shared_write_cmd2.write_shared_cmd(command)
            break
        else:
            shared_write_cmd2.write_shared_cmd(command)
            break

        time.sleep(5)

# --------------------------------------------------
if __name__ == "__main__":
    check_command_loop()