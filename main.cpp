// Copyright Liu FRANÇOIS 
// Date: 19 September 2025
// License: MIT (see LICENSE.md)


#define NS_PRIVATE_IMPLEMENTATION
#define CA_PRIVATE_IMPLEMENTATION
#define MTL_PRIVATE_IMPLEMENTATION
#include "Foundation/Foundation.hpp"
#include "Metal/Metal.hpp"

typedef std::chrono::microseconds time_unit;
auto unit_name = "microseconds";

#include "GPU.hpp"

#include <iostream>
#include <vector>
#include <chrono>
#include <fitsio.h>


using namespace std;


int index(long naxes[4], int x, int y, int z, int w){
    return (w*(naxes[2]*naxes[1]*naxes[0]) + z*(naxes[1]*naxes[0]) + y*naxes[0] + x);
}

int main(int argc, char* argv[]) {
    auto startMain = std::chrono::high_resolution_clock::now();

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];

        if (arg == "-h" || arg == "--help") {
            std::cout << "Usage: " << argv[0] << " <input.fits> <dimension 1-4> <output.fits>\n\n"
                      << "Arguments:\n"
                      << "  input.fits       Fichier FITS en entrée\n"
                      << "  dimension        Numéro de la dimension à réduire (1 à 4)\n"
                      << "  output.fits      Fichier FITS en sortie\n\n"
                      << "Remarque: l'image à traiter doit se trouver dans le 2ème HDU (Header Data Unit)\n";
            return 0;
        }
    }

    if (argc == 1){
        std::cout << "Aucun argument fourni." << std::endl;
        return 0;
    }

    if (argc < 8){
        std::cout << "Pas assez argument fourni." << std::endl;
        return 0;
    }


    std::string fits_path = argv[1];
    std::string new_fits_path = argv[6];
    std::string function = argv[7];
    new_fits_path = "!"+new_fits_path;

    if (function != "shift" && function != "-shift"){
        std::cout << function << " n'est pas fonction valide." << std::endl;
        return 0;
    }




    MTL::Device *device = MTL::CreateSystemDefaultDevice();

    std::cout << "Running on " << device->name()->utf8String() << std::endl;


    int hdutype;
    int naxis;
    long naxes[4] = {1,1,1,1};
    long fpixel[4] = {0,0,0,0};
    long lpixel[4] = {1,1,1,1};
    long inc[4] = {1,1,1,1};

    fpixel[0] = std::stoi(argv[2]);
    fpixel[1] = std::stoi(argv[3]);
    fpixel[2] = std::stoi(argv[4]);
    fpixel[3] = std::stoi(argv[5]);

    long nelements = 1;
    int bitpix;
    int status = 0;

    long new_nelements = 1;
    long new_naxes[4] = {0,0,0,0};
    long new_fpixel[4] = {1,1,1,1};

    fitsfile* fptr;

    if (fits_open_file(&fptr, fits_path.c_str(), READONLY, &status)) {
        std::cerr << "Erreur: impossible d'ouvrir le fichier FITS : " << fits_path << "\n";
        fits_report_error(stderr, status);
        return status;
    }
    
    fits_movabs_hdu(fptr, 2, &hdutype, &status);
    fits_get_img_param(fptr, 4, &bitpix, &naxis, naxes, &status);

    for (int i = 0; i != naxis; i++){
        if (fpixel[i] > naxes[i] || fpixel[i] < -1){
            std::cout << fpixel[i] << " n'est pas un indice valide." << std::endl;
            return 0;
        }  
    }

    std::cout << "Dimensions du cube = [";
    for (int i=0; i<naxis; i++) {
        nelements *= naxes[i];
        if (fpixel[i] == -1){
            new_nelements *= naxes[i];
            lpixel[i] = naxes[i]-1+1;
            fpixel[i] = 0+1;
            new_naxes[i] = naxes[i];
            std::cout << naxes[i] << (i<naxis-1 ? ", " : "");
        }
        else{
            fpixel[i] += 1;
            lpixel[i] = fpixel[i];
            new_naxes[i] = 1;
            std::cout << 1 << (i<naxis-1 ? ", " : "");
        }
        
    }
    std::cout << "]" << std::endl;
    std::cout << "Nombre total de voxels = " << nelements << std::endl;
    std::cout << "Nombre total de voxels = " << new_nelements << std::endl;
    
    float bzero = 0;
    fits_read_key(fptr, TFLOAT, "BZERO", &bzero, NULL, &status);
    //uint32_t nelementIn = static_cast<uint32_t>(arrayLength);

    MTL::Buffer *naxesIn = device->newBuffer(4 * sizeof(long), MTL::ResourceStorageModeManaged);
    MTL::Buffer *cubeIn = device->newBuffer(new_nelements * sizeof(float), MTL::ResourceStorageModeManaged);
    MTL::Buffer *result = device->newBuffer(new_nelements * sizeof(float), MTL::ResourceStorageModeManaged);
    MTL::Buffer *nelementIn = device->newBuffer(&new_nelements, sizeof(long), MTL::ResourceStorageModeShared);
    MTL::Buffer *bzeroIn = device->newBuffer(sizeof(float), MTL::ResourceStorageModeManaged);


    auto startRead = std::chrono::high_resolution_clock::now();
    fits_read_subset(fptr, TFLOAT, fpixel, lpixel, inc, nullptr, (float*)cubeIn->contents(), nullptr, &status);
    cubeIn->didModifyRange(NS::Range::Make(0, new_nelements * sizeof(float)));

    auto stopRead = std::chrono::high_resolution_clock::now();
    auto durationRead = std::chrono::duration_cast<time_unit>(stopRead - startRead).count();
    std::cout << "temps fits_read : " << (float)durationRead/1000000 << std::endl;

    float *bzero_CPU = (float*) bzeroIn->contents();

    memcpy((uint8_t*)naxesIn->contents(), new_naxes, sizeof(long) * 4);
    bzero_CPU[0] = bzero;

    auto startCalcul = std::chrono::high_resolution_clock::now();
    MetalOperations *arrayOps = new MetalOperations(device);
    if (function == "shift"){
        arrayOps->shift(naxesIn, cubeIn, result, bzeroIn, nelementIn, new_nelements);
    }

    if (function == "-shift"){
        arrayOps->shift2(naxesIn, cubeIn, result, nelementIn, new_nelements);
    }

    auto stop = std::chrono::high_resolution_clock::now();
    auto durationMain = std::chrono::duration_cast<time_unit>(stop - startMain).count();
    std::cout << "temps main = " << (float)durationMain/1000000 << std::endl;

    auto durationCalcul = std::chrono::duration_cast<time_unit>(stop - startCalcul).count();
    std::cout << "temps calcul = " << (float)durationCalcul/1000000 << std::endl;

    float* resultPtr = (float*) result->contents();
    float* cubePtr = (float*) cubeIn->contents();

    printf("\n\n");
    printf("result Voxel (0) = %.1f\n", resultPtr[0]);
    printf("result Voxel (1) = %.1f\n", resultPtr[1]);
    printf("result Voxel (-1) = %.1f\n", resultPtr[new_nelements-1]);
    printf("result Voxel (-2) = %.1f\n", resultPtr[new_nelements-2]);
    printf("\n\n");

    fits_close_file(fptr, &status);
    status = 0;
    fptr = nullptr;

    if (fits_create_file(&fptr, new_fits_path.c_str(), &status)) {
        fits_report_error(stderr, status);
        return status;
    }

    if (fits_create_img(fptr, FLOAT_IMG, 4, new_naxes, &status)) {
        fits_report_error(stderr, status);
        return status;
    }

    if (fits_write_pix(fptr, TFLOAT, new_fpixel, new_nelements, resultPtr, &status)) {
        fits_report_error(stderr, status);
        return status;
    }

    if (fits_close_file(fptr, &status)) {
        fits_report_error(stderr, status);
        return status;
    }

    cubeIn->release();
    result->release();
    naxesIn->release();
    bzeroIn->release();

    return 0;
}