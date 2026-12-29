class Video:
    def __init__(self, name, res, width, height, ext, bit, ss):
        self.name = name
        self.res = res
        self.width = width
        self.height = height
        self.ext = ext
        self.bit = bit
        self.ss = ss


cqs = ['20', '32', '43', '55']
folder = '{videos}'
output = '{saida}'
root = '{build}'
limit = '30'
passes = '2'

versions = [
    'collect_features'
]

sequences = [
    # 240p
    Video('bus_cif', '240p', '352', '288', 'y4m', '8', 'i420'),
    Video('PierSeaSide_640x360_2997fps_10bit_420', '240p', '640', '360', 'y4m', '10', 'i420'),
    Video('SpeedBag_640x360_2997', '240p', '640', '360', 'y4m', '8', 'i420'),
    
    #480p
    Video('CosmosTreeTrunk_sdr_2048x858_25_8bit', '480p', '2048', '858', 'y4m', '8', 'i420'),
    Video('RaceHorsesC_832x480_30', '480p', '832', '480', 'yuv', '8', 'i420'),
    Video('washdc_422_4sif', '480p', '640', '480', 'y4m', '8', 'i422'),
    
    #720p
    Video('SlideShow_1280x720_20', '720p','1280', '720', 'yuv', '8', 'i420'),
    Video('Vidyo3_1280x720_60', '720p','1280', '720', 'yuv', '8', 'i420'),
    Video('Vidyo4_1280x720_60', '720p','1280', '720', 'yuv', '8', 'i420'),
    
    #1080p
    Video('BasketballDrive_1920x1080_50', '1080p', '1920', '1080', 'yuv', '8', 'i420'),
    Video('BQTerrace_1920x1080_60', '1080p', '1920', '1080', 'yuv', '8', 'i420'),
    Video('touchdown_pass_1080p_60f', '1080p', '1920', '1080', 'y4m', '8', 'i422'),
]

for sequence in sequences:
    print('mkdir ' + output + sequence.name)
    for version in versions:
        print('mkdir ' + output + sequence.name + '/' + version)

print('\n')

for sequence in sequences:
    for version in versions:
        for cq in cqs:
            # random access
            print(
                './' + root + version + '/aomenc -w ' + sequence.width + ' -h ' + sequence.height +
                ' --verbose --psnr --frame-parallel=0 --tile-columns=0 --passes=' + passes + ' --cpu-used=0 --threads=1 '
                                                                                             '--kf-min-dist=1000 --kf-max-dist=1000 --end-usage=q --lag-in-frames=19 --cq-level=' +
                cq + ' --limit=' + limit + ' --' + sequence.ss + ' --bit-depth=' + sequence.bit + ' --input-bit-depth=' + sequence.bit
                + ' -o ' + output + sequence.name + '/' + version + '/cq' + cq + '.webm ' +
                folder + sequence.res + '/' + sequence.name + '.' + sequence.ext + ' > ' + output + sequence.name +
                '/' + version + '/cq' + cq + '.log 2>&1 &')
