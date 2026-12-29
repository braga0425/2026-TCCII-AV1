<a id="english"></a>

# PreGW: A Machine Learning-Based Solution for Reducing the Computational Cost of Global Warped Motion Compensation in the AV1 Encoder

[Português](#portugues) | **English**

Code, data and notebooks for the undergraduate thesis **"PreGW: A Machine Learning-Based Solution for Reducing the Computational Cost of Global Warped Motion Compensation in the AV1 Encoder"**. The thesis, the notebooks and the comments added to the code are written in Portuguese.

Global Warped Motion Compensation (GWMC) estimates, for each reference frame, a motion model for the whole frame. Many of these estimations end up discarded. PreGW is a logistic regression with 30 features that runs inside _libaom_ **before** the estimation: if the discard probability is greater than or equal to 0.5, the estimation for that reference is skipped.

## _libaom_ version

The reference software is **_libaom_**, version `v3.15.1`, but at a commit on the main branch, 70 commits after that tag:

|                |                                                                                                                               |
| -------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| Repository     | https://aomedia.googlesource.com/aom                                                                                          |
| **Commit**     | [`4cea455cabe16fabad4a8020b4dee269d157f0ef`](https://aomedia.googlesource.com/aom/+/4cea455cabe16fabad4a8020b4dee269d157f0ef) |
| `git describe` | `v3.15.1-70-g4cea455cab`                                                                                                      |
| Date           | October 6, 2026                                                                                                               |
| Message        | _Fix one scaled ref index in compound motion search._                                                                         |

Use exactly this commit. The files in `leonardo/` fully replace the original ones, and `encoder.h` and `encodeframe.c` changed between the tag and the commit.

## Structure

```
leonardo/     modified libaom files and new files;
datasets/     raw collected features: training (50 videos) and test (12 videos);
notebooks/    feature cleaning, training and testing of the classifiers;
scripts/      encoding commands, parallel execution and merging of the CSVs.
```

_libaom_ is not included: the `aom/` folder is cloned in step 1 below.

### _libaom_ files

| File in `leonardo/`                          | Destination in `aom/` | What changes                                                                                |
| -------------------------------------------- | --------------------- | ------------------------------------------------------------------------------------------- |
| `global_motion_facade.c`                     | `av1/encoder/`        | Feature collection, assembly of the 30 model inputs and the decision to skip the estimation |
| `encodeframe.c`                              | `av1/encoder/`        | Ablation flag around the GWMC call                                                          |
| `encoder.h`                                  | `av1/encoder/`        | `av1_compute_gm_leonardo` timer, which measures the inference                               |
| `aomenc.c`                                   | `apps/`               | Passes the output file name to the collector                                                |
| `av1.cmake`                                  | `av1/`                | Adds the new files to the build                                                             |
| `features_collect.c`, `features_collect.h`   | `leonardo/` (new)     | Collector: writes the 592 features and the label to a CSV                                   |
| `gwmc_folds_linear.c`, `gwmc_folds_linear.h` | `leonardo/` (new)     | Model exported to C and the PreGW and Ablation flags                                        |

## How do I build it?

Requirements: Git, CMake (3.16 or newer), Perl, Make and a C/C++ compiler. NASM or Yasm is only needed to build on x86 without the `-DAOM_TARGET_CPU=generic` option, which was used in the experiments.

Ninja is optional and can replace Make: add `-G Ninja` to `cmake` and use `ninja` instead of `make` in step 4. It was not used on the server that ran the experiments, only in local tests, with no concern for performance, to check that everything was working.

**1. Clone this repository and _libaom_, at the correct commit:**

```bash
git clone https://github.com/braga0425/2026-TCCII-AV1.git
cd 2026-TCCII-AV1
git clone https://aomedia.googlesource.com/aom
git -C aom checkout 4cea455cabe16fabad4a8020b4dee269d157f0ef
git -C aom describe      # v3.15.1-70-g4cea455cab
```

**2. Copy the modified files:**

```bash
cp leonardo/aomenc.c aom/apps/
cp leonardo/av1.cmake aom/av1/
cp leonardo/encoder.h leonardo/encodeframe.c leonardo/global_motion_facade.c aom/av1/encoder/
mkdir -p aom/leonardo
cp leonardo/features_collect.* leonardo/gwmc_folds_linear.* aom/leonardo/
```

**3. Choose the configuration:**

The four configurations in the thesis come from the same code. The flags are in `aom/leonardo/features_collect.h` (the first one) and in `aom/leonardo/gwmc_folds_linear.h` (the other two):

| Configuration                     | `LEONARDO_COLLECT_FEATURES` | `LEONARDO_GWMC_MODELO` | `LEONARDO_GWMC_ABLATION` | Folder used by the scripts |
| --------------------------------- | :-------------------------: | :--------------------: | :----------------------: | -------------------------- |
| Feature collection                |              1              |           0            |            0             | `builds/collect_features`  |
| Original ("Padrão" in the thesis) |              0              |           0            |            0             | `builds/default`           |
| Ablation (without GWMC)           |              0              |           0            |            1             | `builds/ablation`          |
| **PreGW** (as in this repository) |              0              |           1            |            0             | `builds/collect_times`     |

There is no need to change the flags every time you want to use another configuration: you can build each one separately, in a different build folder, and keep all four ready at the same time. The flags only need to be set before each build; after that, each executable is independent of the others.

`gwmc_folds_linear.h` also holds the decision threshold (`LEONARDO_GWMC_LIMIAR`, 0.5) and `LEONARDO_GWMC_DEBUG`, which writes the features and the probability of each decision to `gwmc_debug.csv`.

**4. Build:**

Example for PreGW, with the same options used in the experiments:

```bash
cmake -S aom -B builds/collect_times -DAOM_TARGET_CPU=generic -DCONFIG_AV1_DECODER=0 \
      -DENABLE_DOCS=0 -DCONFIG_COLLECT_COMPONENT_TIMING=1
make -C builds/collect_times aomenc
./builds/collect_times/aomenc --help | grep "AV1 Encoder"   # 3.15.1-70-g4cea455cab
```

Options used:

- `-DAOM_TARGET_CPU=generic`: builds only the C code, without processor-specific optimizations (SIMD). The encoder is slower, but all configurations were measured this way. Keep this option if you want to compare times with those in the thesis;
- `-DCONFIG_AV1_DECODER=0`: does not build the decoder, which is not used here;
- `-DENABLE_DOCS=0`: does not generate the _libaom_ documentation, which would require Doxygen;
- `-DCONFIG_COLLECT_COMPONENT_TIMING=1`: writes the time of each function to the log. It is off by default in _libaom_ and is required to measure the GWMC time.

The `aomenc` target builds only the encoder; without it, `make` also builds the _libaom_ tests and examples. To build in parallel, add `-j$(nproc)`.

For another configuration, change the flags and build in another folder. The flags are part of the code, so rebuilding an old folder applies the current values to it.

These steps were checked on Windows 11 with GCC (MinGW) and `-DAOM_TARGET_CPU=generic`: with Ninja for all four configurations and with Make (`-G "MinGW Makefiles"` and `mingw32-make`) for PreGW. The experiments in the thesis were run on a Linux server.

## How do I encode a video?

```bash
./builds/collect_times/aomenc -w 352 -h 288 --i420 --bit-depth=8 --input-bit-depth=8 \
    --passes=2 --cpu-used=0 --threads=1 --kf-min-dist=1000 --kf-max-dist=1000 \
    --end-usage=q --cq-level=32 --lag-in-frames=19 --limit=30 \
    --frame-parallel=0 --tile-columns=0 --psnr --verbose \
    -o bus_cq32.webm bus_cif.y4m > bus_cq32.log 2>&1
```

These parameters were used for both the collection and the evaluation (Section 5.1 and Table 2 of the thesis):

- `--cpu-used=0`: the slowest _libaom_ preset, which enables the most complete set of tools and makes it possible to evaluate GWMC in its most complete configuration. A single 30-frame 1080p encode took up to 18.6 hours;
- `--threads=1`: a single thread, so that parallelism does not interfere with the order of the decisions or with the time measurements;
- `--end-usage=q` and `--cq-level`: constant quality (CQ) rate control. Each video was encoded with CQ 20, 32, 43 and 55;
- `--lag-in-frames=19`: enables random access, in which future frames are encoded before earlier ones and used as references;
- `--kf-max-dist=1000`: makes only the first frame of each video an intra frame;
- `--passes=2` and `--limit=30`: two passes and 30 frames per video.

The log contains the bitrate, the PSNR, the total time and, because of `CONFIG_COLLECT_COMPONENT_TIMING`, the time of each function. The GWMC time is the `av1_compute_global_motion_time` line, which already includes the PreGW inference.

### Scripts

| Script                                       | Purpose                                                       |
| -------------------------------------------- | ------------------------------------------------------------- |
| `generate_videos_encode_command_train.py`    | Commands for the training collection (50 videos × 4 CQs)      |
| `generate_videos_encode_command_test.py`     | Commands for the test collection (12 videos × 4 CQs)          |
| `generate_videos_encode_command_default.py`  | Commands for the original encoder (12 results videos × 4 CQs) |
| `generate_videos_encode_command_ablation.py` | Commands for the Ablation, on the same 12 videos              |
| `generate_videos_encode_command_results.py`  | Commands for PreGW, on the same 12 videos                     |
| `run.sh`                                     | Runs a list of commands in parallel, one per core (Linux)     |
| `concat_dataset.py`                          | Merges the collector CSVs into a single file                  |

The generators only print the commands. Run them from the root of the repository, where `builds/` is located:

```bash
python scripts/generate_videos_encode_command_default.py > commands.txt
grep '^mkdir' commands.txt | sed 's/^mkdir/mkdir -p/' | sh
grep 'aomenc' commands.txt > tasks.txt
bash scripts/run.sh tasks.txt      # progress in script_output.txt
```

Before that, adapt the scripts to your computer. The names in braces, such as `{videos}` and `{build}`, stand in for the paths used in the experiments: replace them with your own, organized however you prefer.

- **Generators:** the three placeholders are at the beginning of each file: `{videos}` is the video folder, `{saida}` is the output folder and `{build}` is the folder that contains the encoders (`builds/`, if you followed the steps above). All three must end with `/`, and `{build}` must be relative to the folder where the commands will be run.
- **Subfolders:** the commands expect the videos to be separated by resolution (`{videos}240p/bus_cif.y4m`) and one encoder per configuration (`{build}default/aomenc`). If your structure is different, change the `versions` list (the folder name of each encoder) or the way the command is assembled, at the end of the file.
- **`run.sh`:** change `n_nucleos` to the number of cores of the machine where it will run (the `nproc` command shows this number). The value 24 is that of the server used in the experiments. At the end of the queue, idle cores are kept busy with a throwaway encode, whose command has three placeholders:
  - `{build}`: the folder of one of the encoders, without a trailing `/` (for example, `builds/default`). In the generators, `{build}` is the folder that contains all of them;
  - `{video}`: an 8-bit 4:2:0 1080p video that is not in the datasets;
  - `{trash}`: an existing folder for the throwaway files, also without a trailing `/`.

The videos are not in the repository. They come from the sets used in Kolodziejski's work, selected by resolution and content type according to the AOMedia common test conditions, and were obtained from the [Xiph.Org test video collection](https://media.xiph.org/video/). The lists are in the generators and in Appendix A of the thesis.

## Datasets

| File                      | Videos | Samples | Discard (`discard` = 1) |
| ------------------------- | -----: | ------: | ----------------------: |
| `datasets/gwmc_train.csv` |     50 |   7,486 |                   45.0% |
| `datasets/gwmc_test.csv`  |     12 |   1,987 |                   37.8% |

Each row is one GWMC estimation (one frame with one reference), with 592 features and the `discard` label: 1 if the motion model was discarded and 0 if it was adopted in the frame header. The data are exactly as they came out of the encoder, uncleaned and in random order. No test video is in the training set.

There is also a third set, the **results** set: the 12 videos used to measure BD-BR and time. It does not generate features.

**To redo the collection:** with the collection configuration, `aomenc` writes a CSV next to each output video, with the suffix `_gwmc.csv`. `concat_dataset.py` looks for these files in the results folder and merges them all into one:

```bash
python scripts/concat_dataset.py <results_folder> datasets/new   # creates datasets/new_gwmc.csv
```

## Notebooks

```bash
pip install scikit-learn==1.9.1 imbalanced-learn==0.14.2 pandas==3.1.1 numpy==2.3.5 \
            xgboost==3.4.1 catboost==1.2.10 pyarrow matplotlib seaborn jupyterlab
```

Versions used with Python 3.14. All notebooks are saved with their outputs.

| Order | Notebook                                                             | What it does                                                                                 | In the thesis           |
| :---: | -------------------------------------------------------------------- | -------------------------------------------------------------------------------------------- | ----------------------- |
|   1   | [`features/train_features`](notebooks/features/train_features.ipynb) | Feature cleaning: 592 → 94                                                                   | Table 5                 |
|   2   | [`models/train_folds`](notebooks/models/train_folds.ipynb)           | Logistic regression with 94 features and selection of the 30                                 | Tables 17, 18 and 19    |
|   3   | [`models/train_pregw`](notebooks/models/train_pregw.ipynb)           | Logistic regression with 30 features and export to C                                         | Table 19                |
|   4   | [`models/train_xgboost`](notebooks/models/train_xgboost.ipynb)       | XGBoost with 94 features                                                                     | Table 18                |
|   5   | [`models/train_catboost`](notebooks/models/train_catboost.ipynb)     | CatBoost with 94 features                                                                    | Table 18                |
|   6   | [`models/models_compare`](notebooks/models/models_compare.ipynb)     | The models side by side on the same folds, including the 30 features reselected in each fold | Tables 18 and 19, p. 59 |
|   –   | [`models/test_folds`](notebooks/models/test_folds.ipynb)             | **Test on the 12 videos**                                                                    | Table 20                |

`test_folds` does not depend on the others: it reads the two CSVs in `datasets/`, trains on the 50 videos, evaluates on the 12 and checks that the model is the same as the one in `leonardo/gwmc_folds_linear.c`. It takes about 20 seconds.

`models_compare` reruns the models from notebooks 2 to 5, on the same folds, and shows the results side by side. It uses the files written by `train_features` and `train_folds`. This notebook and `train_catboost` are the slowest: allow 20 to 30 minutes for each one.

The notebooks already use the repository paths. The intermediate files are not included: first run `train_features`, which generates `gwmc_features.parquet`, and then `train_folds`, which generates `gwmc_folds.parquet`.

`train_pregw` reads the `gwmc_folds.parquet` written by `train_folds`. Run `train_folds` before each run of `train_pregw`: when it finishes, `train_pregw` rewrites that file with the same 30 features in a different order, and a C file generated from it would not follow the input order used in the encoder. The C file it generates has the same coefficients as `leonardo/gwmc_folds_linear.c`; in the repository, the flags were moved to `gwmc_folds_linear.h`.

## Results

### Classifiers

Nested cross-validation, with five folds split by video and 94 features (mean ± standard deviation). F1 of the discard class, threshold 0.5:

| Model               |            F1 |           AUC |
| ------------------- | ------------: | ------------: |
| Logistic regression | 0.769 ± 0.059 | 0.852 ± 0.041 |
| XGBoost             | 0.761 ± 0.071 | 0.863 ± 0.062 |
| CatBoost            | 0.771 ± 0.062 | 0.866 ± 0.046 |

Test of the logistic regression on the 12 videos that were not part of the training:

|                   | 94 features | 30 features (in the encoder) |
| ----------------- | ----------: | ---------------------------: |
| **F1**            |   **0.697** |                    **0.655** |
| AUC               |       0.830 |                        0.791 |
| Precision         |       0.681 |                        0.638 |
| Recall            |       0.715 |                        0.672 |
| Balanced accuracy |       0.756 |                        0.721 |

Cross-validation of the 30-feature model gives an F1 of 0.810, but this value is optimistic: the 30 features were selected using all 50 videos. When the selection is redone in each fold, using only the training videos, the F1 is 0.732 ± 0.081 and the AUC is 0.837 ± 0.055 (`models_compare`), closer to the test result.

### Encoder

Average over the 12 results videos, relative to the original encoder. A positive BD-BR is a loss in coding efficiency; a negative ΔT is a time saving:

|                                           |  BD-BR |  GWMC ΔT | Total ΔT |
| ----------------------------------------- | -----: | -------: | -------: |
| PreGW                                     | +3.47% |  −56.78% |   +3.51% |
| Ablation                                  | +4.55% | −100.00% |   +3.64% |
| PreGW, without the two Station2 videos    | +0.81% |  −52.52% |   +0.59% |
| Ablation, without the two Station2 videos | +1.56% | −100.00% |   −0.40% |

PreGW cuts more than half of the GWMC time, but does not reduce the total encoding time. The efficiency loss is concentrated in the two versions of Station2, a video with strong camera zoom. The per-video values and the discussion are in Chapter 6 of the thesis.

## Credits and License

- **Author:** Leonardo Braga Westphal
- **Advisor:** Prof. Dr. Luciano Volcan Agostini
- **Co-advisor:** William Kolodziejski, MSc

The code in this repository is under the 2-clause BSD License (`LICENSE`). The files derived from _libaom_ (`aomenc.c`, `av1.cmake`, `encodeframe.c`, `encoder.h` and `global_motion_facade.c`) follow the project's original license: the 2-clause BSD License and the Alliance for Open Media Patent License 1.0 (`leonardo/LICENSE` and `leonardo/PATENTS`).

If you have any questions, just open an [issue on GitHub](https://github.com/braga0425/2026-TCCII-AV1/issues).

<a id="portugues"></a>

# [PT-BR] PreGW: Uma Solução Baseada em Aprendizado de Máquina para a Redução do Custo Computacional da Compensação de Movimento Distorcido Global do Codificador AV1

**Português** | [English](#english)

Código, dados e notebooks do Trabalho de Conclusão de Curso **"PreGW: Uma Solução Baseada em Aprendizado de Máquina para a Redução do Custo Computacional da Compensação de Movimento Distorcido Global do Codificador AV1"**.

A Compensação de Movimento Distorcido Global (GWMC, _Global Warped Motion Compensation_) estima, para cada quadro de referência, um modelo de movimento do quadro inteiro. Muitas dessas estimações terminam descartadas. O PreGW é uma regressão logística com 30 features, executada dentro do _libaom_ **antes** da estimação: se a probabilidade de descarte for maior ou igual a 0,5, a estimação daquela referência é pulada.

## Versão do _libaom_

O software de referência é o **_libaom_**, na versão `v3.15.1`, porém em um commit do ramo principal, 70 commits depois dela:

|                |                                                                                                                               |
| -------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| Repositório    | https://aomedia.googlesource.com/aom                                                                                          |
| **Commit**     | [`4cea455cabe16fabad4a8020b4dee269d157f0ef`](https://aomedia.googlesource.com/aom/+/4cea455cabe16fabad4a8020b4dee269d157f0ef) |
| `git describe` | `v3.15.1-70-g4cea455cab`                                                                                                      |
| Data           | 6 de outubro de 2026                                                                                                          |
| Mensagem       | _Fix one scaled ref index in compound motion search._                                                                         |

Use exatamente esse commit. Os arquivos de `leonardo/` substituem os originais por inteiro, e `encoder.h` e `encodeframe.c` mudaram entre a tag e o commit.

## Estrutura

```
leonardo/     arquivos do libaom alterados e arquivos novos;
datasets/     features coletadas para tratamento: treino (50 vídeos) e teste (12 vídeos);
notebooks/    limpeza das features, treino e teste dos classificadores;
scripts/      comandos de codificação, execução em paralelo e junção dos CSVs.
```

O _libaom_ não está incluído: a pasta `aom/` é clonada no passo 1 abaixo.

### Arquivos do _libaom_

| Arquivo em `leonardo/`                       | Destino em `aom/`  | O que muda                                                                              |
| -------------------------------------------- | ------------------ | --------------------------------------------------------------------------------------- |
| `global_motion_facade.c`                     | `av1/encoder/`     | Coleta das features, montagem das 30 entradas do modelo e decisão de pular a estimação; |
| `encodeframe.c`                              | `av1/encoder/`     | Flag do Ablation em volta da chamada da GWMC;                                           |
| `encoder.h`                                  | `av1/encoder/`     | Temporizador `av1_compute_gm_leonardo`, que mede a inferência;                          |
| `aomenc.c`                                   | `apps/`            | Informa ao coletor o nome do arquivo de saída;                                          |
| `av1.cmake`                                  | `av1/`             | Inclui os arquivos novos na compilação;                                                 |
| `features_collect.c`, `features_collect.h`   | `leonardo/` (novo) | Coletor: grava as 592 features e o rótulo em CSV;                                       |
| `gwmc_folds_linear.c`, `gwmc_folds_linear.h` | `leonardo/` (novo) | Modelo exportado para C e flags do PreGW e do Ablation.                                 |

## Como compilar?

Requisitos: Git, CMake (3.16 ou mais novo), Perl, Make e um compilador C/C++. O NASM ou o Yasm só são necessários para compilar em x86 sem a opção `-DAOM_TARGET_CPU=generic`, que foi usada nos experimentos.

O Ninja é opcional e pode substituir o Make: acrescente `-G Ninja` ao `cmake` e troque o `make` por `ninja` no passo 4. Ele não foi usado no servidor dos experimentos, apenas em testes locais, sem foco em desempenho, para verificar se tudo estava funcionando.

**1. Clonar este repositório e o _libaom_, no commit correto:**

```bash
git clone https://github.com/braga0425/2026-TCCII-AV1.git
cd 2026-TCCII-AV1
git clone https://aomedia.googlesource.com/aom
git -C aom checkout 4cea455cabe16fabad4a8020b4dee269d157f0ef
git -C aom describe      # v3.15.1-70-g4cea455cab
```

**2. Copiar os arquivos alterados:**

```bash
cp leonardo/aomenc.c aom/apps/
cp leonardo/av1.cmake aom/av1/
cp leonardo/encoder.h leonardo/encodeframe.c leonardo/global_motion_facade.c aom/av1/encoder/
mkdir -p aom/leonardo
cp leonardo/features_collect.* leonardo/gwmc_folds_linear.* aom/leonardo/
```

**3. Escolher a configuração:**

As quatro configurações da Monografia saem do mesmo código. As flags ficam em `aom/leonardo/features_collect.h` (a primeira) e em `aom/leonardo/gwmc_folds_linear.h` (as outras duas):

| Configuração                         | `LEONARDO_COLLECT_FEATURES` | `LEONARDO_GWMC_MODELO` | `LEONARDO_GWMC_ABLATION` | Pasta usada pelos scripts |
| ------------------------------------ | :-------------------------: | :--------------------: | :----------------------: | ------------------------- |
| Coleta de features                   |              1              |           0            |            0             | `builds/collect_features` |
| Original (Padrão)                    |              0              |           0            |            0             | `builds/default`          |
| Ablation (sem a GWMC)                |              0              |           0            |            1             | `builds/ablation`         |
| **PreGW** (como está no repositório) |              0              |           1            |            0             | `builds/collect_times`    |

Não é preciso trocar as flags toda vez que for usar outra configuração: é possível compilar cada uma separadamente, em uma pasta de build diferente, e manter as quatro prontas ao mesmo tempo. As flags só precisam ser ajustadas antes de cada compilação; depois disso, cada executável é independente dos outros.

Em `gwmc_folds_linear.h` também ficam o limiar de decisão (`LEONARDO_GWMC_LIMIAR`, 0,5) e `LEONARDO_GWMC_DEBUG`, que grava as features e a probabilidade de cada decisão em `gwmc_debug.csv`.

**4. Compilar:**

Exemplo para o PreGW, com as mesmas opções usadas nos experimentos:

```bash
cmake -S aom -B builds/collect_times -DAOM_TARGET_CPU=generic -DCONFIG_AV1_DECODER=0 \
      -DENABLE_DOCS=0 -DCONFIG_COLLECT_COMPONENT_TIMING=1
make -C builds/collect_times aomenc
./builds/collect_times/aomenc --help | grep "AV1 Encoder"   # 3.15.1-70-g4cea455cab
```

Opções usadas:

- `-DAOM_TARGET_CPU=generic`: compila só o código em C, sem as otimizações específicas do processador (SIMD). O codificador fica mais lento, mas todas as configurações foram medidas assim. Para comparar tempos com os da Monografia, mantenha esta opção;
- `-DCONFIG_AV1_DECODER=0`: não compila o decodificador, que não é usado aqui;
- `-DENABLE_DOCS=0`: não gera a documentação do _libaom_, que exigiria o Doxygen;
- `-DCONFIG_COLLECT_COMPONENT_TIMING=1`: grava no log o tempo de cada função. Vem desligado no _libaom_ e é necessário para medir o tempo da GWMC.

O alvo `aomenc` compila apenas o codificador; sem ele, o `make` compila também os testes e os exemplos do _libaom_. Para compilar em paralelo, acrescente `-j$(nproc)`.

Para outra configuração, mude as flags e compile em outra pasta. As flags fazem parte do código, então recompilar uma pasta antiga aplica nela os valores atuais.

Estes passos foram conferidos no Windows 11 com GCC (MinGW) e `-DAOM_TARGET_CPU=generic`: com o Ninja nas quatro configurações e com o Make (`-G "MinGW Makefiles"` e `mingw32-make`) na do PreGW. Os experimentos da Monografia foram executados em um servidor Linux.

## Como codificar?

```bash
./builds/collect_times/aomenc -w 352 -h 288 --i420 --bit-depth=8 --input-bit-depth=8 \
    --passes=2 --cpu-used=0 --threads=1 --kf-min-dist=1000 --kf-max-dist=1000 \
    --end-usage=q --cq-level=32 --lag-in-frames=19 --limit=30 \
    --frame-parallel=0 --tile-columns=0 --psnr --verbose \
    -o bus_cq32.webm bus_cif.y4m > bus_cq32.log 2>&1
```

Estes foram os parâmetros usados na coleta e na avaliação (Seção 5.1 e Tabela 2 da Monografia):

- `--cpu-used=0`: o _preset_ mais lento do _libaom_, que ativa o conjunto mais completo de ferramentas e permite avaliar a GWMC em sua configuração mais completa. Uma codificação de 30 quadros em 1080p chegou a 18,6 horas;
- `--threads=1`: uma única _thread_, para que o paralelismo não interfira na ordem das decisões nem nas medições de tempo;
- `--end-usage=q` e `--cq-level`: controle de taxa por qualidade constante (CQ). Cada vídeo foi codificado com CQ 20, 32, 43 e 55;
- `--lag-in-frames=19`: habilita o acesso aleatório, em que quadros futuros são codificados antes dos anteriores e usados como referência;
- `--kf-max-dist=1000`: faz com que apenas o primeiro quadro de cada vídeo seja intra;
- `--passes=2` e `--limit=30`: duas passadas e 30 quadros por vídeo.

O log traz a taxa de bits, o PSNR, o tempo total e, por causa do `CONFIG_COLLECT_COMPONENT_TIMING`, o tempo de cada função. O tempo da GWMC é a linha `av1_compute_global_motion_time`, que já inclui a inferência do PreGW.

### Scripts

| Script                                       | Função                                                              |
| -------------------------------------------- | ------------------------------------------------------------------- |
| `generate_videos_encode_command_train.py`    | Comandos da coleta de treino (50 vídeos × 4 CQs);                   |
| `generate_videos_encode_command_test.py`     | Comandos da coleta de teste (12 vídeos × 4 CQs);                    |
| `generate_videos_encode_command_default.py`  | Comandos do codificador original (12 vídeos de resultados × 4 CQs); |
| `generate_videos_encode_command_ablation.py` | Comandos do Ablation, nos mesmos 12 vídeos;                         |
| `generate_videos_encode_command_results.py`  | Comandos do PreGW, nos mesmos 12 vídeos;                            |
| `run.sh`                                     | Executa uma lista de comandos em paralelo, um por núcleo (Linux);   |
| `concat_dataset.py`                          | Junta os CSVs do coletor em um só.                                  |

Os geradores só imprimem os comandos. Execute-os a partir da raiz do repositório, onde fica `builds/`:

```bash
python scripts/generate_videos_encode_command_default.py > comandos.txt
grep '^mkdir' comandos.txt | sed 's/^mkdir/mkdir -p/' | sh
grep 'aomenc' comandos.txt > tarefas.txt
bash scripts/run.sh tarefas.txt      # progresso em script_output.txt
```

Antes, ajuste os scripts ao seu computador. Os nomes entre chaves, como `{videos}` e `{build}`, estão no lugar dos caminhos usados nos experimentos: troque pelos seus, na organização que preferir.

- **Geradores:** os três marcadores ficam no início de cada arquivo: `{videos}` é a pasta dos vídeos, `{saida}` é a pasta dos resultados e `{build}` é a pasta dos codificadores (`builds/`, se você seguiu os passos acima). Os três precisam terminar com `/` e o `{build}` deve ser relativo à pasta de onde os comandos serão executados.
- **Subpastas:** os comandos esperam os vídeos separados por resolução (`{videos}240p/bus_cif.y4m`) e um codificador por configuração (`{build}default/aomenc`). Se a sua estrutura for outra, mude a lista `versions` (nome da pasta de cada codificador) ou a montagem do comando, no fim do arquivo.
- **`run.sh`:** altere `n_nucleos` para o número de núcleos da máquina onde for rodar (o comando `nproc` mostra esse número). O valor 24 é o do servidor usado nos experimentos. No fim da fila, os núcleos livres são ocupados com uma codificação descartável, e o comando dela tem três marcadores:
  - `{build}`: a pasta de um dos codificadores, sem `/` no fim (por exemplo, `builds/default`). Nos geradores, `{build}` é a pasta que contém todos eles;
  - `{video}`: um vídeo 1080p em 4:2:0 de 8 bits, que não esteja nos datasets;
  - `{trash}`: uma pasta já existente para os arquivos descartáveis, também sem `/` no fim.

Os vídeos não estão no repositório. Eles vêm dos conjuntos usados nos trabalhos de Kolodziejski, selecionados por resolução e tipo de conteúdo segundo as condições comuns de teste da AOMedia, e foram obtidos da [coleção de vídeos de teste da Xiph.Org](https://media.xiph.org/video/). As listas estão nos geradores e no Apêndice A da Monografia.

## Datasets

| Arquivo                   | Vídeos | Amostras | Descarte (`discard` = 1) |
| ------------------------- | -----: | -------: | -----------------------: |
| `datasets/gwmc_train.csv` |     50 |    7.486 |                    45,0% |
| `datasets/gwmc_test.csv`  |     12 |    1.987 |                    37,8% |

Cada linha é uma estimação da GWMC (um quadro com uma referência), com 592 features e o rótulo `discard`: 1 se o modelo de movimento foi descartado e 0 se foi adotado no cabeçalho do quadro. Os dados estão como saíram do codificador, sem limpeza e em ordem aleatória. Nenhum vídeo de teste está no treino.

Há ainda um terceiro conjunto, o de **resultados**: os 12 vídeos usados para medir BD-BR e tempo. Ele não gera features.

**Para refazer a coleta:** com a configuração de coleta, o `aomenc` grava um CSV ao lado de cada vídeo de saída, com o final `_gwmc.csv`. O `concat_dataset.py` procura esses arquivos na pasta dos resultados e junta todos em um só:

```bash
python scripts/concat_dataset.py <pasta_dos_resultados> datasets/novo   # gera datasets/novo_gwmc.csv
```

## Notebooks

```bash
pip install scikit-learn==1.9.1 imbalanced-learn==0.14.2 pandas==3.1.1 numpy==2.3.5 \
            xgboost==3.4.1 catboost==1.2.10 pyarrow matplotlib seaborn jupyterlab
```

Versões usadas com Python 3.14. Todos os notebooks estão salvos com as saídas.

| Ordem | Notebook                                                             | O que faz                                                                                | Na Monografia          |
| :---: | -------------------------------------------------------------------- | ---------------------------------------------------------------------------------------- | ---------------------- |
|   1   | [`features/train_features`](notebooks/features/train_features.ipynb) | Limpeza das features: 592 → 94;                                                          | Tabela 5               |
|   2   | [`models/train_folds`](notebooks/models/train_folds.ipynb)           | Regressão logística com 94 features e escolha das 30;                                    | Tabelas 17, 18 e 19    |
|   3   | [`models/train_pregw`](notebooks/models/train_pregw.ipynb)           | Regressão logística com 30 features e exportação para C;                                 | Tabela 19              |
|   4   | [`models/train_xgboost`](notebooks/models/train_xgboost.ipynb)       | XGBoost com 94 features;                                                                 | Tabela 18              |
|   5   | [`models/train_catboost`](notebooks/models/train_catboost.ipynb)     | CatBoost com 94 features;                                                                | Tabela 18              |
|   6   | [`models/models_compare`](notebooks/models/models_compare.ipynb)     | Os modelos lado a lado nos mesmos folds, incluindo as 30 features refeitas em cada fold; | Tabelas 18 e 19, p. 59 |
|   –   | [`models/test_folds`](notebooks/models/test_folds.ipynb)             | **Teste nos 12 vídeos**.                                                                 | Tabela 20              |

O `test_folds` não depende dos outros: lê os dois CSVs de `datasets/`, treina nos 50 vídeos, avalia nos 12 e confere se o modelo é o mesmo de `leonardo/gwmc_folds_linear.c`. Leva cerca de 20 segundos.

O `models_compare` roda de novo os modelos dos notebooks 2 a 5, nos mesmos folds, e mostra os resultados lado a lado. Ele usa os arquivos gravados pelo `train_features` e pelo `train_folds`. Ele e o `train_catboost` são os mais demorados: reserve de 20 a 30 minutos para cada um.

Os notebooks já usam os caminhos do repositório. Os arquivos intermediários não estão incluídos: rode primeiro o `train_features`, que gera o `gwmc_features.parquet`, e depois o `train_folds`, que gera o `gwmc_folds.parquet`.

O `train_pregw` lê o `gwmc_folds.parquet` gravado pelo `train_folds`. Rode o `train_folds` antes de cada execução dele: ao terminar, o `train_pregw` regrava esse arquivo com as mesmas 30 features em outra ordem, e um C gerado a partir daí não seguiria a ordem de entrada usada no codificador. O C que ele gera tem os mesmos coeficientes de `leonardo/gwmc_folds_linear.c`; no repositório, as flags foram separadas em `gwmc_folds_linear.h`.

## Resultados

### Classificadores

Validação cruzada aninhada, com cinco folds separados por vídeo e 94 features (média ± desvio-padrão). F1 da classe descarte, limiar 0,5:

| Modelo              |            F1 |           AUC |
| ------------------- | ------------: | ------------: |
| Regressão logística | 0,769 ± 0,059 | 0,852 ± 0,041 |
| XGBoost             | 0,761 ± 0,071 | 0,863 ± 0,062 |
| CatBoost            | 0,771 ± 0,062 | 0,866 ± 0,046 |

Teste da regressão logística nos 12 vídeos que não participaram do treino:

|                     | 94 features | 30 features (no codificador) |
| ------------------- | ----------: | ---------------------------: |
| **F1**              |   **0,697** |                    **0,655** |
| AUC                 |       0,830 |                        0,791 |
| Precisão            |       0,681 |                        0,638 |
| Revocação           |       0,715 |                        0,672 |
| Acurácia balanceada |       0,756 |                        0,721 |

A validação cruzada do modelo de 30 features dá F1 de 0,810, mas esse valor é otimista: as 30 features foram escolhidas com todos os 50 vídeos. Refazendo a escolha em cada fold, só com os vídeos de treino, o F1 é de 0,732 ± 0,081 e a AUC, de 0,837 ± 0,055 (`models_compare`), mais perto do resultado do teste.

### Codificador

Média dos 12 vídeos de resultados em relação ao codificador original. BD-BR positivo é perda de eficiência; ΔT negativo é economia de tempo:

|                                |  BD-BR | ΔT da GWMC | ΔT total |
| ------------------------------ | -----: | ---------: | -------: |
| PreGW                          | +3,47% |    −56,78% |   +3,51% |
| Ablation                       | +4,55% |   −100,00% |   +3,64% |
| PreGW, sem as duas Station2    | +0,81% |    −52,52% |   +0,59% |
| Ablation, sem as duas Station2 | +1,56% |   −100,00% |   −0,40% |

O PreGW corta mais da metade do tempo da GWMC, mas não reduz o tempo total de codificação. A perda de eficiência se concentra nas duas versões de Station2, um vídeo com forte zoom da câmera. Os valores por vídeo e a discussão estão no Capítulo 6 da Monografia.

## Créditos e Licença

- **Autor:** Leonardo Braga Westphal
- **Orientador:** Prof. Dr. Luciano Volcan Agostini
- **Coorientador:** Me. William Kolodziejski

O código deste repositório está sob a licença BSD de 2 cláusulas (`LICENSE`). Os arquivos derivados do _libaom_ (`aomenc.c`, `av1.cmake`, `encodeframe.c`, `encoder.h` e `global_motion_facade.c`) seguem a licença original do projeto: BSD de 2 cláusulas e Alliance for Open Media Patent License 1.0 (`leonardo/LICENSE` e `leonardo/PATENTS`).

Em caso de dúvida, é só abrir uma [issue no GitHub](https://github.com/braga0425/2026-TCCII-AV1/issues).
