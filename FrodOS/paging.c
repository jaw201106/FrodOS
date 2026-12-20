#include "paging.h"
#include "pmm.h"
#include "shell.h"

// Statically align our core kernel page directory to a 4KB boundary
__attribute__((aligned(4096))) static uint32_t kernel_page_directory[ENTRIES_PER_TABLE];

// Allocate space for initial page tables to identity-map the kernel lower region
__attribute__((aligned(4096))) static uint32_t low_kernel_tables[3][ENTRIES_PER_TABLE];

void map_page(uint32_t virtual_addr, uint32_t physical_addr, uint32_t flags) {
    uint32_t dir_index = virtual_addr >> 22;
    uint32_t table_index = (virtual_addr >> 12) & 0x3FF;

    // If the page table for this 4MB region doesn't exist yet, allocate one!
    if (!(kernel_page_directory[dir_index] & PAGE_PRESENT)) {
        uint32_t new_table_phys = (uint32_t)pmm_alloc_pages(1);
        if (!new_table_phys) {
            kprint("Paging Error: OOM allocating new page table!\n");
            return;
        }

        // Zero out the new page table (works because PMM frames are in identity-mapped low RAM,
        // or make sure PMM hands out frames below 12MB for page tables)
        uint32_t* new_table = (uint32_t*)new_table_phys;
        for (int i = 0; i < ENTRIES_PER_TABLE; i++) {
            new_table[i] = 0;
        }

        // Attach it to the page directory with user + write permissions
        kernel_page_directory[dir_index] = (new_table_phys & ~0xFFF) | PAGE_PRESENT | PAGE_WRITE | PAGE_USER;
    }

    // Extract the physical page table pointer address (masking away flag bits)
    uint32_t* table = (uint32_t*)(kernel_page_directory[dir_index] & ~0xFFF);
    table[table_index] = (physical_addr & ~0xFFF) | flags;

    // Flush TLB for this virtual address so the CPU sees the new mapping immediately
    __asm__ volatile ("invlpg (%0)" : : "r"(virtual_addr) : "memory");
}

void unmap_page(uint32_t virtual_addr) {
    uint32_t dir_index = virtual_addr >> 22;
    uint32_t table_index = (virtual_addr >> 12) & 0x3FF;

    if (!(kernel_page_directory[dir_index] & PAGE_PRESENT)) {
        return;
    }

    uint32_t* table = (uint32_t*)(kernel_page_directory[dir_index] & ~0xFFF);
    table[table_index] = 0;

    // Flush TLB so the CPU doesn't keep using the stale cached page
    __asm__ volatile ("invlpg (%0)" : : "r"(virtual_addr) : "memory");
}

uint32_t get_physical_addr(uint32_t virtual_addr) {
    uint32_t dir_index = virtual_addr >> 22;
    uint32_t table_index = (virtual_addr >> 12) & 0x3FF;

    if (!(kernel_page_directory[dir_index] & PAGE_PRESENT)) {
        return 0;
    }

    uint32_t* table = (uint32_t*)(kernel_page_directory[dir_index] & ~0xFFF);
    if (!(table[table_index] & PAGE_PRESENT)) {
        return 0;
    }

    // Return clean 4KB-aligned physical frame address
    return table[table_index] & ~0xFFF;
}

void init_paging(void) {
    // 1. Clear out the page directory
    for (int i = 0; i < ENTRIES_PER_TABLE; i++) {
        kernel_page_directory[i] = 0 | PAGE_WRITE;
    }

    // 2. Clear out our early low page tables
    for (int t = 0; t < 3; t++) {
        for (int i = 0; i < ENTRIES_PER_TABLE; i++) {
            low_kernel_tables[t][i] = 0;
        }
    }

    // 3. Connect low tables to the directory (Maps first 12MB: 0x0 to 0xBFFFFF)
    for (uint32_t t = 0; t < 3; t++) {
        kernel_page_directory[t] = ((uint32_t)&low_kernel_tables[t]) | PAGE_PRESENT | PAGE_WRITE | PAGE_USER;

        for (uint32_t i = 0; i < ENTRIES_PER_TABLE; i++) {
            uint32_t physical_address = (t * ENTRIES_PER_TABLE + i) * PAGE_SIZE;
            // Identity map: supervisor-only by default (no PAGE_USER)
            low_kernel_tables[t][i] = physical_address | PAGE_PRESENT | PAGE_WRITE;
        }
    }

    // 4. Load the page directory into the CPU's CR3 register
    switch_page_directory(kernel_page_directory);

    // 5. Flip the paging enablement bit in CR0 register via inline assembly
    __asm__ volatile (
        "mov %%cr0, %%eax\n"
        "or $0x80000000, %%eax\n"
        "mov %%eax, %%cr0\n"
        ::: "eax"
    );
    kprint("VMM Engine Activated: MMU Hardware 32-Bit Paging is now Online.\n");
}

void switch_page_directory(uint32_t* directory) {
    __asm__ volatile("mov %0, %%cr3" :: "r"(directory));
}
