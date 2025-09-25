import pygame
from libs import tiles
import random


scale = 5
Block_sprites = tiles.TileSet("data/3Dblox.png", 16, 16)
pygame.init()
screen = pygame.display.set_mode((640,640))
pygame.display.set_caption("Istometric_Renderer")
clock = pygame.time.Clock()
startpos_x=round((640/2)-8*scale)#312
"""wmap = [
    [
        [
            1, 1
        ],
        [
            1, 1
        ]
    ],
    [
        [
            1, 1
        ],
        [
            1, 1
        ]
    ]
]"""
def create_wmap(x,y,z):
    wmap = []
    for _ in range(z):
        temp1=[]
        for _ in range(y):
            temp2=[]
            for _ in range(x):
                temp2.append(random.randint(1,17))
            temp1.append(temp2)
        wmap.append(temp1)
    return wmap
wmap = create_wmap(4,4,5)
run = True
while run:
    screen.fill((0, 0, 255))
    wmap = create_wmap(4,4,5)
    for event in pygame.event.get():
        if event.type == pygame.QUIT:
            run = False
    startpos_y = len(wmap)*8*scale+8
    zcordcount = 0
    ycordcount = 0
    xcordcount = 0
    i = 0
    for zcord in wmap:
        for ycord in zcord:
            for xcord in ycord:
                x = startpos_x + 8*xcordcount*scale - 8*ycordcount*scale
                y = startpos_y + 4*xcordcount*scale + 4*ycordcount*scale - 8*zcordcount*scale
                screen.blit(Block_sprites.get_tile_scalled(xcord, (16*scale, 16*scale)), (x,y))
                xcordcount+=1
                i+=1
                print(i, " ", xcordcount, " ", ycordcount, " ", zcordcount, " ", x, " ", y)
            ycordcount+=1
            xcordcount=0
        zcordcount+=1
        ycordcount=0
    pygame.display.flip()
    clock.tick(1)