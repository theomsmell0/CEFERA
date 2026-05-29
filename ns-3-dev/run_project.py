import subprocess
import os

NS3_PATH = "/home/theo/scratch/myproject/ns-3-dev"
EXT_MODULES = "/home/theo/scratch/myproject/external_modules"
CONDA_ENV = "fa_5glena_2"

# Clear old logs
print("Limpando logs antigos...")
for f in [
    "sim_results/FA/fa_results.csv", 
    "sim_results/FA/fa_results_per_client.csv",
    "sim_results/network/net_client_stats.csv"
]:
    abs_f = os.path.join(NS3_PATH, f)
    if os.path.exists(abs_f):
        os.remove(abs_f)

shm_init = f"{EXT_MODULES}/shared_dr.so && {EXT_MODULES}/shared_cmd.so"
server_param = f"conda run -n {CONDA_ENV} python {NS3_PATH}/fa/server_params.py"
network_run = f"cd {NS3_PATH} && ./ns3 run OptmTx_UMi_algorithm"
fa_run = f"conda run -n {CONDA_ENV} python {NS3_PATH}/fa/run_fa.py"
plot_run = f"conda run -n {CONDA_ENV} python {NS3_PATH}/plot_boxplots.py"

# Use a single shell command to run everything sequentially
full_command = f"{shm_init} && {server_param} && {network_run} && {fa_run} && {plot_run}"

print(f"Iniciando sequência de simulação automatizada (Ambiente: {CONDA_ENV})...")
print(f"Comando completo: {full_command}")

# Run the command and capture output
try:
    subprocess.run(full_command, shell=True, check=True)
    print("\nSimulação e plotagem concluídas com sucesso!")
except subprocess.CalledProcessError as e:
    print(f"\nErro durante a execução: {e}")