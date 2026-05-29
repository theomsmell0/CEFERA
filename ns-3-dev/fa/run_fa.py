import subprocess
import platform
import os
import shlex
import time  # Import the time module

def open_terminal_and_run(command):
    # Run the command directly without gnome-terminal for better compatibility
    process = subprocess.Popen(command, shell=True)
    return process

if __name__ == "__main__":
    # Get the current directory where the script is located
    current_directory = os.path.dirname(os.path.abspath(__file__))

    # Construct the commands to run server2_14.py and client2_14.py
    # Using 'python' instead of 'python3' to respect the conda environment
    first_command = f"python {shlex.quote(os.path.join(current_directory, 'server2_14_csv.py'))}"
    second_command = f"python {shlex.quote(os.path.join(current_directory, 'client2_14_csv.py'))}"
    
    # Run up to 15 rounds
    rounds = 15
    wait_time_seconds = 121  # Increased wait time between iterations (in seconds)

    for roundx in range(1, rounds + 1):
        print(f"\nStarting round {roundx}...")

        # Open the first terminal and run the first command
        process1 = open_terminal_and_run(first_command)
    
        # Open the second terminal and run the second command
        process2 = open_terminal_and_run(second_command)
        
        # Wait for both processes to complete before proceeding to the next round
        process1.wait()
        process2.wait()

        # Optionally, short wait between rounds to ensure smooth transition
        print(f"Waiting for {wait_time_seconds} seconds before starting round {roundx + 1}...")
        time.sleep(wait_time_seconds)  # Short wait time between iterations
        
        print(f"Round {roundx} completed.")
        
    print("\nAll iterations completed.")

