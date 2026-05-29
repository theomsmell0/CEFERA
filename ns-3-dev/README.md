# Artigo Ricardo - ns-3 Project

Este repositório contém o código-fonte e as simulações para o projeto ns-3.

## Configuração Necessária

Para a execução correta do projeto, siga os passos abaixo:

### 1. Ajuste de Diretórios
**Importante:** Você deve revisar os scripts e arquivos de configuração para trocar todos os caminhos de diretório fixos pelo caminho correspondente na sua máquina local.

### 2. Memória Compartilhada e Binários
É necessário compilar todos os módulos de memória compartilhada e organizá-los:

1.  Na raiz do projeto, crie uma pasta chamada `external_modules`.
2.  Compile os módulos de memória compartilhada necessários.
3.  Coloque os binários resultantes (arquivos `.so`, etc.) dentro da pasta `external_modules`.

```bash
mkdir external_modules
```

### 3. Execução do Projeto
Para iniciar o projeto e rodar as simulações, utilize o seguinte comando:

```bash
python3 run_project.py
```
*(Nota: Verifique se o nome do arquivo principal é `run_project.py` ou `run_python.py` conforme sua estrutura atual).*

---
*Nota: A pasta `external_modules` deve ser mantida localmente e geralmente não deve ser enviada para o controle de versão se contiver binários compilados específicos do sistema.*
