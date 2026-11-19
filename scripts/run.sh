bashpid=$$
input=$1
if test -z "$input"; then
    echo "Please specify a file with tasks!"
    exit 0
fi

if [ ! -f $input ]; then
    echo "File not found!"
    exit 0
fi

function cleanup {
    echo "Exiting, killing tasks..." >>script_output.txt
    echo "Exiting, killing tasks..."
    kill ${nucleo[@]}
    echo "Done" >>script_output.txt
    echo "Done"
}
trap cleanup EXIT

nucleo=()
tarefa_nucleo=()
n_nucleos=24
idle=()

experimento=()
nome_experimento=()
n_experimentos=0
index_experimentos=0

start=$(date +'%s')
cont=0

echo "Task started in $(date)" >script_output.txt
echo "Script PID: $bashpid" >>script_output.txt

for ((i = 0; i < n_nucleos; i++)); do
    nucleo[i]='0'
    idle[i]='0'
done

echo "" >>script_output.txt
echo "$n_nucleos cpus available" >>script_output.txt
echo "" >>script_output.txt
echo "Tasks on $input:" >>script_output.txt

while IFS= read -r line; do
    # Leitura arquivo de entrada
    experimento[n_experimentos]=$line
    A="$(cut -d'>' -f2 <<<"$line")"
    A="$(cut -d' ' -f2 <<<"$A")"
    nome_experimento[n_experimentos]=$A

    ((n_experimentos++))

    echo -- Task \"$n_experimentos\" -- ${nome_experimento[n_experimentos-1]}>>script_output.txt
    echo $line >>script_output.txt
    echo "" >>script_output.txt

done <"$input"
echo "Total: $n_experimentos tasks" >>script_output.txt
echo "" >>script_output.txt

while true; do
    cont='0'
    for ((i = 0; i < n_nucleos; i++)); do
        # Se nucleo tem um PID associado
        if [[ ! " ${nucleo[i]} " =~ " 0 " ]]; then
            # Se o PID está sendo excutado
            if kill -0 ${nucleo[i]} >/dev/null 2>&1; then
                # Se não é idle
                if [[ ! " ${idle[i]} " =~ " 1 " ]]; then
                    ((cont++))
                fi
            else
                if [[ ! " ${idle[i]} " =~ " 1 " ]]; then
                    echo "Core $i: PID ${nucleo[i]} Finished (${tarefa_nucleo[i]}) [$(date)]" >>script_output.txt
                fi
                nucleo[i]='0'

            fi
        fi
        
        sleep 1s
        
        # Se o nucleo não está sendo usado
        if [[ " ${nucleo[i]} " =~ " 0 " ]]; then
            # Se ainda há experimentos
            if (($index_experimentos  <  $n_experimentos)) ; then
                eval "taskset -c $i ${experimento[index_experimentos]}"
                eval "disown"
                nucleo[i]=$!
                tarefa_nucleo[i]=${nome_experimento[index_experimentos]}
                ((index_experimentos++))
                echo "Core $i: Assigning task \"$index_experimentos\" (${nome_experimento[index_experimentos-1]}) with PID ${nucleo[i]} [$(date)]" >>script_output.txt
                ((cont++))
            else
                # Se ja terminou todos, preencher com atividade descartavel
                if [[ " ${idle[i]} " =~ " 0 " ]]; then
                    echo "Core $i: Running idle task [$(date)]" >>script_output.txt
                fi
                idle[i]='1'
                eval "taskset -c $i ./builds/collect_features/aomenc -w 1920 -h 1080 --verbose --psnr --frame-parallel=0 --tile-columns=0 --passes=2 --cpu-used=0 --threads=1 --kf-min-dist=1000 --kf-max-dist=1000 --end-usage=q --lag-in-frames=19 --cq-level=20 --limit=15 --i420  --bit-depth=8 --input-bit-depth=8 -o /home/lbraga/results/trash/idle_core${i}.webm /dados/videos/1080p/ParkScene_1920x1080_24.yuv > /home/lbraga/results/trash/idle_${i}.log 2>&1 & disown"
                nucleo[i]=$!
            fi
        fi
    done
    # Se todos os nucleos estão ociosos, terminar execução
    if [[ " $cont " =~ " 0 " ]]; then
        echo "" >>script_output.txt
        echo "All tasks completed" >>script_output.txt
        #kill ${nucleo[@]}
        echo "Tasks finished on $(date)" >>script_output.txt
        finish=$(date +'%s')
        total="$((finish - start))"
        echo "Total time in seconds: $total s" >>script_output.txt
        echo "" >>script_output.txt
        exit 1
    fi
    sleep 1s
done
