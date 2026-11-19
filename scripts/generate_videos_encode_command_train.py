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
folder = '/dados/videos/'
output = '/home/lbraga/results/collect_features/'
root = 'builds/'
limit = '30'
passes = '2'

versions = [
    'collect_features'
]

sequences = [
    #144p
    Video('akiyo_qcif', '144p', '176', '144', 'yuv', '8', 'i420'),
    Video('bridge-close_qcif', '144p','176', '144', 'yuv', '8', 'i420'),
    Video('bridge-far_qcif', '144p','176', '144', 'yuv', '8', 'i420'),
    Video('carphone_qcif', '144p', '176', '144', 'yuv', '8', 'i420'),
    Video('claire_qcif', '144p','176', '144', 'yuv', '8', 'i420'),
    Video('coastguard_qcif', '144p', '176', '144', 'yuv', '8', 'i420'),
    Video('container_qcif', '144p', '176', '144', 'yuv', '8', 'i420'),
    Video('grandma_qcif', '144p','176', '144', 'yuv', '8', 'i420'),
    Video('hall_qcif', '144p','176', '144', 'yuv', '8', 'i420'),
    Video('highway_qcif', '144p', '176', '144', 'yuv', '8', 'i420'),

    # 240p
    Video('BasketballPass_416x240_50', '240p', '416', '240', 'yuv', '8', 'i420'),
    Video('BlowingBubbles_416x240_50', '240p', '416', '240', 'yuv', '8', 'i420'),
    Video('foreman_cif', '240p', '352', '288', 'y4m', '8', 'i420'),
    Video('garden_sif', '240p', '352', '240', 'y4m', '8', 'i420'),
    Video('husky_cif', '240p', '352', '288', 'y4m', '8', 'i420'),
    Video('mobile_sif', '240p', '352', '240', 'y4m', '8', 'i420'),
    Video('RaceHorses_416x240_30', '240p', '416', '240', 'yuv', '8', 'i420'),
    Video('stefan_sif', '240p', '352', '240', 'y4m', '8', 'i420'),
    Video('tennis_sif', '240p', '352', '240', 'y4m', '8', 'i420'),
    Video('tt_sif', '240p', '352', '240', 'y4m', '8', 'i420'),
    
    #480p
    Video('BasketballDrill_832x480_50', '480p', '832', '480', 'yuv', '8', 'i420'),
    Video('BQMall_832x480_60', '480p', '832', '480', 'yuv', '8', 'i420'),
    Video('city_4cif', '480p', '704', '480', 'y4m', '8', 'i420'),
    Video('flower_garden_422_ntsc', '480p', '720', '486', 'y4m', '8', 'i422'),
    Video('football_422_4sif', '480p', '640', '480', 'y4m', '8', 'i422'),
    Video('intros_422_4sif', '480p', '640', '480', 'y4m', '8', 'i422'),
    Video('mobile_calendar_422_4sif', '480p', '640', '480', 'y4m', '8', 'i422'),
    Video('PartyScene_832x480_50', '480p', '832', '480', 'yuv', '8', 'i420'),
    Video('soccer_4cif', '480p', '704', '480', 'y4m', '8', 'i420'),
    Video('vtc1nw_422_4sif', '480p', '640', '480', 'y4m', '8', 'i422'),
    Video('washdc_422_4sif', '480p', '640', '480', 'y4m', '8', 'i422'),
    
    #720p
    Video('720p50_shields_ter', '720p', '1280', '720', 'y4m', '8', 'i420'),
    Video('ducks_take_off_420_720p50', '720p', '1280', '720', 'y4m', '8', 'i420'),
    Video('FourPeople_1280x720_60', '720p', '1280', '720', 'yuv', '8', 'i420'),
    Video('Johnny_1280x720_60', '720p', '1280', '720', 'yuv', '8', 'i420'),
    Video('KristenAndSara_1280x720_60', '720p', '1280', '720', 'yuv', '8', 'i420'),
    Video('Netflix_RollerCoaster_720p_60fps_10bit_420', '720p', '1280', '720', 'y4m', '10', 'i420'),
    Video('old_town_cross_420_720p50', '720p', '1280', '720', 'y4m', '8', 'i420'),
    Video('park_joy_420_720p50', '720p', '1280', '720', 'y4m', '8', 'i420'),
    Video('PierSeaSide_1280x720_2997fps_10bit_420', '720p', '1280', '720', 'y4m', '10', 'i420'),
    Video('WestWindEasy_1280x720p30_420', '720p', '1280', '720', 'y4m', '8', 'i420'),
    
    #1080p
    Video('ArenaOfValor_1920x1080_60_8bit_420', '1080p', '1920', '1080', 'yuv', '8', 'i420'),
    Video('blue_sky_1080p25', '1080p', '1920', '1080', 'y4m', '8', 'i420'),
    Video('CrowdRun_1920x1080_25', '1080p', '1920', '1080', 'yuv', '8', 'i420'),
    Video('ducks_take_off_1080p50', '1080p', '1920', '1080', 'y4m', '8', 'i420'),
    Video('Kimono1_1920x1080_24', '1080p', '1920', '1080', 'yuv', '8', 'i420'),
    Video('park_joy_1080p50', '1080p', '1920', '1080', 'y4m', '8', 'i420'),
    Video('ParkScene_1920x1080_24', '1080p', '1920', '1080', 'yuv', '8', 'i420'),
    Video('ReadySteadyGo_1920x1080_120fps_420_8bit_YUV', '1080p', '1920', '1080', 'yuv', '8', 'i420'),
    Video('SolLevanteDragons_1920x1080p24_hdr10', '1080p', '1920', '1080', 'y4m', '10', 'i420'),
    Video('SolLevanteFace_1920x1080p24_hdr10', '1080p', '1920', '1080', 'y4m', '10', 'i420'),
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
