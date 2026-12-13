import os
from PIL import Image
import numpy as np
import tinify
import json
tinify.key = "wVpPhJMwN51KQ2hNwk1FjV8JDZWJqn4Z"
#compress_image_config={}
#compress_list=[]
index=0
compress_num=0
result=0

  
#压缩图片
def compress(file):
    global compress_num
    compress_num+=1
    print("start compress image :",file[index:])
    size_0=os.path.getsize(file)/1024  #压缩前大小
    try:
        source = tinify.from_file(file)
        source.to_file(file)
        size_1=os.path.getsize(file)/1024 #压缩后大小
        print(u'压缩前大小：',size_0,"压缩后大小：",size_1)
    except tinify.errors.AccountError:
        print('Key 使用量已超，请更新 Key，')
def imageSize(file):
    global compress_num
    global result
    compress_num+=1
    size=os.path.getsize(file)/1024 #压缩后大小
    result+=size
    print(file[index:]+" 资源大小为：",size)
def imageMemory(file):
    global compress_num
    global result
    compress_num+=1
    img = Image.open(file)
    size=img.width*img.height*(32/8)/1024/1024
    result+=size
    print(file[index:]+" 所占内存大小为：",size)
    


# 遍历所有的图片
def allImageList(path,imgList):
    files= os.listdir(path)
    for file in files:
        p=os.path.join(path,file)
        if os.path.isfile(p):
            if file.endswith(".png") or file.endswith(".jpg") or file.endswith(".PNG") or file.endswith(".JPG"):
                imgList.append(p)
        elif os.path.isdir(p):
            allImageList(p,imgList)
  
if __name__=="__main__":
    print('=========================欢迎使用cocos image  作者：杨宗宝====================')
    print('=============================请选择需要执行的操作=============================')
    print('============================1.计算所有图片资源大小============================')
    print('===========================2.预算所有图片所占内存大小=========================')
    print('======================3.通过tinify压缩指定目录下所有图片==================')
    print('============================4.过tinif压缩指定路径图片========================')
    print('===========================获取所有图片资源大小成功：=========================')

    type=input('请输入操作ID:')
    if type != '1' and type !='2' and type!='3'and type!='4':
        print('===============================未输入正常的操作ID============================')
    else:
        imgList=[]
        result=0
        path=os.path.join(os.getcwd(),"assets")
        index=len(path)
        if type=='1' or type=='2':
            allImageList(path,imgList)
        if type=='1':
            for file in imgList:
                imageSize(file)
            if result>1024:
                result=result/1024
                print('===========================获取所有图片资源大小成功：'+str(result)+' m')
            else:
                print('===========================获取所有图片资源大小成功：'+str(result)+' kb')
        elif type=='2':
            for file in imgList:
                imageMemory(file)
            print('===========================获取所有图片占用内存大小成功：'+str(result)+" m")
        elif type=='3':
            folder=input('请输入要压缩的图片目录路径:').strip().strip('"')
            if not os.path.isdir(folder):
                print('===============================目录不存在============================')
            else:
                imgList=[]
                index=len(folder.rstrip('\\/'))+1
                allImageList(folder,imgList)
                if not imgList:
                    print('======================该目录下没有可压缩的图片========================')
                for file in imgList:
                    compress(file)
        elif type=='4':
            path=input('请输入图片路径:')
            compress(path)

    print('==============================image 操作处理完成============================')
   
