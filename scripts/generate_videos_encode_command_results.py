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
    'collect_times'
]

sequences = [
    # 240p
    Video('BQSquare_416x240_60', '240p', '416', '240', 'yuv', '8', 'i420'),
    Video('Flowervase_416x240_30', '240p', '416', '240', 'yuv', '8', 'i420'),
    Video('tempete_cif', '240p', '352', '288', 'yuv', '8', 'i420'),
    
    #480p
    Video('aspen_480p_30f', '480p', '854', '480', 'y4m', '8', 'i420'),
    Video('into_tree_480p_30f', '480p', '854', '480', 'y4m', '8', 'i420'),
    Video('station2_480p25', '480p', '854', '480', 'y4m', '8', 'i420'),

    #720p
    Video('in_to_tree_420_720p50', '720p', '1280', '720', 'y4m', '8', 'i420'),
    Video('Netflix_DrivingPOV_1280x720_60fps_8bit_420_120f', '720p', '1280', '720', 'yuv', '8', 'i420'),
    Video('mobcal_720p_30f', '720p', '1280', '720', 'y4m', '8', 'i420'),
    
    #1080p
    Video('aspen_1080p', '1080p', '1920', '1080', 'y4m', '8', 'i420'),
    Video('in_to_tree_1080p50', '1080p', '1920', '1080', 'y4m', '8', 'i420'),
    Video('station2_1080p25_60f', '1080p', '1920', '1080', 'y4m', '8', 'i420'),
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
