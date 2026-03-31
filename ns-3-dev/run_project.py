import subprocess
import sys


NS3_PATH = "/home/theo/scratch/myproject/ns-3-dev"


server_param = f"python3 {NS3_PATH}/scratch/fa-5glena/fa/server_params.py"


network_run = f"cd {NS3_PATH} && ./ns3 run 'OptmTx_UMi_algorithm'"


fa_run = f"python3 {NS3_PATH}/scratch/fa-5glena/fa/run_fa.py"


full_command = f'gnome-terminal -- bash -c "{server_param} && {network_run} ; {fa_run} ; echo \'Processo Finalizado. Pressione qualquer tecla...\'; read"'

print("Iniciando sequência de simulação...")
print(f"Comando NS-3: {network_run}")


subprocess.run(full_command, shell=True)