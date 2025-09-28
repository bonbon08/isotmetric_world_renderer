import random

class world_map:
    def __init__(self, size):
        self.wmap = [[[]]]
        self.x, self.y, self.z = size
    def create_random(self):
        self.wmap = []
        for _ in range(self.z):
            temp1=[]
            for _ in range(self.y):
                temp2=[]
                for _ in range(self.x):
                    temp2.append(random.randint(1,17))
                temp1.append(temp2)
            self.wmap.append(temp1)
    def create_island(self):
        self.wmap = [[[0 for y in range(self.y)] for x in range(self.x)] for z in range(self.y)]
        cx, cy = 4, 4     
        stone_layers = 2   
        for x in range(cx-1, cx+2):    
            for y in range(cy-1, cy+2):  
                for s in range(stone_layers):
                    z = 1 + s
                    if 0 <= x < 8 and 0 <= y < 8 and 0 <= z < 8:
                        self.wmap[z][x][y] = 5  
                top_z = 1 + stone_layers
                self.wmap[top_z][x][y] = random.randint(1,3) 
        self.wmap[top_z+1][cx][cy] = 4  
        self.wmap[top_z+2][cx][cy] = 4  
        leaf_z = top_z + 3
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                xx, yy = cx + dx, cy + dy
                if 0 <= xx < 8 and 0 <= yy < 8 and 0 <= leaf_z < 8:
                    self.wmap[leaf_z][xx][yy] = 6
        if 0 <= leaf_z + 1 < 8:
            self.wmap[leaf_z + 1][cx][cy] = 6 

