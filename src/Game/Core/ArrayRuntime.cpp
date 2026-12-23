#include <stddef.h>

typedef void (*ArrayObjectCallback)(void *, short);

// CodeWarrior stores the element size and count before the first array element.
static const size_t ARRAY_HEADER_SIZE = 16;
static const short CONSTRUCT_COMPLETE = 1;
static const short DESTROY_COMPLETE = -1;

class ArrayConstructionGuard
{
    void *array;
    size_t elementSize;
    size_t elementCount;
    void *destructor;

public:
    size_t constructed;

    ArrayConstructionGuard(void *firstElement, size_t size, size_t count, void *destroy)
    {
        array = firstElement;
        elementSize = size;
        elementCount = count;
        destructor = destroy;
        constructed = elementCount;
    }

    ~ArrayConstructionGuard()
    {
        if (constructed < elementCount && destructor)
        {
            char *element;
            for (element = static_cast<char *>(array) + elementSize * constructed; constructed > 0; constructed--)
            {
                element -= elementSize;
                reinterpret_cast<ArrayObjectCallback>(destructor)(element, DESTROY_COMPLETE);
            }
        }
    }
};

extern "C" void __destroy_new_array(void *array, void *destructor)
{
    if (array)
    {
        if (destructor)
        {
            size_t i, elementCount, elementSize;
            char *element;

            elementSize = *reinterpret_cast<size_t *>(static_cast<char *>(array) - ARRAY_HEADER_SIZE);
            elementCount = *reinterpret_cast<size_t *>(static_cast<char *>(array) - ARRAY_HEADER_SIZE + sizeof(size_t));
            element = static_cast<char *>(array) + elementSize * elementCount;
            for (i = 0; i < elementCount; i++)
            {
                element -= elementSize;
                reinterpret_cast<ArrayObjectCallback>(destructor)(element, DESTROY_COMPLETE);
            }
        }
        ::operator delete[](static_cast<char *>(array) - ARRAY_HEADER_SIZE);
    }
}

extern "C" void __destroy_arr(void *array, void *destructor, size_t elementSize, size_t elementCount)
{
    for (char *element = static_cast<char *>(array) + elementSize * elementCount; elementCount > 0; --elementCount)
    {
        element -= elementSize;
        reinterpret_cast<ArrayObjectCallback>(destructor)(element, DESTROY_COMPLETE);
    }
}

extern "C" void __construct_array(void *array, void *constructor,
    void *destructor, size_t elementSize, size_t elementCount)
{
    ArrayConstructionGuard guard(array, elementSize, elementCount, destructor);
    char *element;
    for (guard.constructed = 0, element = static_cast<char *>(array); guard.constructed < elementCount;
         guard.constructed++, element += elementSize)
        reinterpret_cast<ArrayObjectCallback>(constructor)(element, CONSTRUCT_COMPLETE);
}

extern "C" void *__construct_new_array(void *allocation, void *constructor,
    void *destructor, size_t elementSize, size_t elementCount)
{
    char *firstElement;
    if ((firstElement = static_cast<char *>(allocation)) != NULL)
    {
        size_t *header = reinterpret_cast<size_t *>(firstElement);
        header[0] = elementSize;
        header[1] = elementCount;
        firstElement += ARRAY_HEADER_SIZE;
        if (constructor)
        {
            ArrayConstructionGuard guard(firstElement, elementSize, elementCount, destructor);
            char *element;
            for (guard.constructed = 0, element = firstElement; guard.constructed < elementCount;
                 guard.constructed++, element += elementSize)
                reinterpret_cast<ArrayObjectCallback>(constructor)(element, CONSTRUCT_COMPLETE);
        }
    }
    return firstElement;
}
