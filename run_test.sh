#!/bin/bash

export LD_LIBRARY_PATH=/usr/local/musa/lib:$LD_LIBRARY_PATH


### single decoder
export MTIMGCODEC_EXTENSIONS_PATH=./build/extensions/mtjpeg/
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/jpeg/padlock-406986_640_420.jpg -o ../../..//output/out-jpeg.rgb

export MTIMGCODEC_EXTENSIONS_PATH=./build/extensions/mtjpeg2k/
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/jpeg2k/simple.j2c -o ../../..//output/out-jpeg2k.rgb

export MTIMGCODEC_EXTENSIONS_PATH=./build/extensions/mtbmp/
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/bmp/cat-111793_640.bmp -o ../../..//output/out-bmp.rgb

export MTIMGCODEC_EXTENSIONS_PATH=./build/extensions/libtiff/
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/tiff/cat-1245673_640.tiff -o ../../..//output/out-tiff.rgb

export MTIMGCODEC_EXTENSIONS_PATH=./build/extensions/libjpeg_turbo/
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/jpeg/padlock-406986_640_420.jpg -o ../../..//output/out-jpeg-turbo.rgb

export MTIMGCODEC_EXTENSIONS_PATH=./build/extensions/opencv/
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/jpeg/padlock-406986_640_420.jpg -o ../../..//output/out-jpeg-opencv.rgb
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/jpeg2k/simple.j2c -o ../../..//output/out-jpeg2k-opencv.rgb
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/bmp/cat-111793_640.bmp  -o ../../..//output/out-bmp-opencv.rgb
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/pnm/cat-111793_640.ppm -o ../../..//output/out-pnm-opencv.rgb
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/tiff/cat-1245673_640.tiff -o ../../..//output/out-tiff-opencv.rgb
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/png/cat-1245673_640.png -o ../../..//output/out-png-opencv.rgb
./build/example/nvimtrans_dec/nvimtrans_dec -i ../../../resources/webp/lossy/cat-3113513_640.webp -o ../../..//output/out-webp-opencv.rgb



### single encoder
export MTIMGCODEC_EXTENSIONS_PATH=./build/extensions/mtjpeg/
./build/example/nvimtrans_enc/nvimtrans_enc -i ../../../resources/jpeg/padlock-406986_640_420.jpg -o ../../..//output/out.jpg

export MTIMGCODEC_EXTENSIONS_PATH=./build/extensions/mtjpeg/:./build/extensions/mtjpeg2k/
./build/example/nvimtrans_enc/nvimtrans_enc -i ../../../resources/jpeg/padlock-406986_640_420.jpg --reversible true -o ../../..//output/out.j2c

export MTIMGCODEC_EXTENSIONS_PATH=./build/extensions/mtjpeg/:./build/extensions/mtbmp/
./build/example/nvimtrans_enc/nvimtrans_enc -i ../../../resources/jpeg/padlock-406986_640_420.jpg -o ../../..//output/out.bmp

export MTIMGCODEC_EXTENSIONS_PATH=./build/extensions/mtjpeg/:./build/extensions/mtpnm/
./build/example/nvimtrans_enc/nvimtrans_enc -i ../../../resources/jpeg/padlock-406986_640_420.jpg -o ../../..//output/out.ppm


md5sum -c output/md5_check.txt 
